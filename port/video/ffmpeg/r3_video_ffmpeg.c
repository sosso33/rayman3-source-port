/*
 * port/video/ffmpeg/r3_video_ffmpeg.c — dorsal FFmpeg de la couche vidéo (port/video/r3_video.h) : libavformat pour
 * lire les conteneurs (.mov, .mp4, .mp3, .bik), libavcodec pour décoder (MPEG-4 part 2, Sorenson 1, AAC, MP3, PCM,
 * Bink et son audio), libswscale vers B8G8R8A8, libswresample vers 16 bits entrelacés.
 *
 * Un seul fil : l'appelant tire images et son ; les paquets du fichier lus en avance pour l'autre flux sont rangés
 * dans une file (bornée par la nature des films : son et image entrelacés de près).
 *
 * EN: port/video/ffmpeg/r3_video_ffmpeg.c — FFmpeg backend of the video layer (port/video/r3_video.h): libavformat
 * to
 * read containers (.mov, .mp4, .mp3, .bik), libavcodec to decode (MPEG-4 part 2, Sorenson 1, AAC, MP3, PCM,
 * Bink and its audio), libswscale to B8G8R8A8, libswresample to interleaved 16-bit.
 *
 * A single thread: the caller pulls pictures and sound; file packets read ahead for the other stream are put
 * in a queue (bounded by the nature of the movies: sound and picture closely interleaved).
 */
#include "../r3_video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>

/* ---- File de paquets ---- | EN: ---- Packet queue ---- */
typedef struct r3vf_tdstQueue {
    AVPacket **a_p_stPkt;
    int iHead, iCount, iCap;
} r3vf_tdstQueue;

static int r3vf_bQueuePush(r3vf_tdstQueue *q, AVPacket *p)
{
    if (q->iCount == q->iCap) {
        int iCap = q->iCap ? q->iCap * 2 : 64;
        AVPacket **a = malloc((size_t)iCap * sizeof *a);
        if (a == NULL)
            return 0;
        for (int i = 0; i < q->iCount; i++)
            a[i] = q->a_p_stPkt[(q->iHead + i) % q->iCap];
        free(q->a_p_stPkt);
        q->a_p_stPkt = a;
        q->iHead = 0;
        q->iCap = iCap;
    }
    q->a_p_stPkt[(q->iHead + q->iCount) % q->iCap] = p;
    q->iCount++;
    return 1;
}

static AVPacket *r3vf_p_stQueuePop(r3vf_tdstQueue *q)
{
    AVPacket *p;
    if (q->iCount == 0)
        return NULL;
    p = q->a_p_stPkt[q->iHead];
    q->iHead = (q->iHead + 1) % q->iCap;
    q->iCount--;
    return p;
}

static void r3vf_vQueueFree(r3vf_tdstQueue *q)
{
    AVPacket *p;
    while ((p = r3vf_p_stQueuePop(q)) != NULL)
        av_packet_free(&p);
    free(q->a_p_stPkt);
    memset(q, 0, sizeof *q);
}

/* ---- Film ---- | EN: ---- Movie ---- */
typedef struct r3vf_tdstDecoder {
    AVFormatContext *p_stFmt;       /* fichier d'où viennent ses paquets | EN: file its packets come from */
    int iStream;
    AVCodecContext *p_stCtx;
    r3vf_tdstQueue stQueue;         /* paquets lus d'avance (fichier partagé) | EN: packets read ahead (shared file) */
    int bFlushSent, bDone;
} r3vf_tdstDecoder;

struct R3VID_Movie {
    AVFormatContext *p_stFmt;       /* fichier de l'image | EN: picture file */
    AVFormatContext *p_stAudioFmt;  /* fichier de son séparé, ou NULL | EN: separate sound file, or NULL */
    int bEof, bAudioEof;
    r3vf_tdstDecoder stVideo, stAudio;
    AVFrame *p_stFrame;
    struct SwsContext *p_stSws;
    uint8_t *p_ucPixels;
    uint32_t ulPitch;
    int64_t llFrameCount;
    SwrContext *p_stSwr;
    int16_t *a_wAudio;              /* son converti pas encore rendu | EN: converted sound not yet returned */
    uint32_t ulAudioCap, ulAudioPos, ulAudioLen;
    R3VID_Info stInfo;
};

static int r3vf_bOpenDecoder(r3vf_tdstDecoder *d, AVFormatContext *p_stFmt, int iStream)
{
    const AVCodec *p_stCodec;
    AVStream *p_stStream = p_stFmt->streams[iStream];
    d->p_stFmt = p_stFmt;
    d->iStream = iStream;
    p_stCodec = avcodec_find_decoder(p_stStream->codecpar->codec_id);
    if (p_stCodec == NULL)
        return 0;
    d->p_stCtx = avcodec_alloc_context3(p_stCodec);
    if (d->p_stCtx == NULL || avcodec_parameters_to_context(d->p_stCtx, p_stStream->codecpar) < 0)
        return 0;
    d->p_stCtx->pkt_timebase = p_stStream->time_base;
    d->p_stCtx->thread_count = 1;
    return avcodec_open2(d->p_stCtx, p_stCodec, NULL) >= 0;
}

static void r3vf_vCloseDecoder(r3vf_tdstDecoder *d)
{
    avcodec_free_context(&d->p_stCtx);
    r3vf_vQueueFree(&d->stQueue);
    d->iStream = -1;
}

/* Paquet suivant du décodeur d (NULL : fin de son fichier) | EN: Next packet of decoder d (NULL: end of its file) */
static AVPacket *r3vf_p_stNextPacket(R3VID_Movie *m, r3vf_tdstDecoder *d)
{
    AVPacket *p = r3vf_p_stQueuePop(&d->stQueue);
    int *p_bEof = d->p_stFmt == m->p_stFmt ? &m->bEof : &m->bAudioEof;
    if (p != NULL)
        return p;
    while (!*p_bEof) {
        p = av_packet_alloc();
        if (p == NULL || av_read_frame(d->p_stFmt, p) < 0) {
            av_packet_free(&p);
            *p_bEof = 1;
            break;
        }
        if (p->stream_index == d->iStream)
            return p;
        /* paquet de l'autre décodeur du même fichier : rangé ; sinon jeté (pistes de langue non choisies…)
         * EN: packet of the other decoder of the same file: queued; otherwise dropped (unchosen language tracks…) */
        if (d->p_stFmt == m->p_stFmt) {
            r3vf_tdstDecoder *o = d == &m->stVideo ? &m->stAudio : &m->stVideo;
            if (o->p_stCtx != NULL && o->p_stFmt == m->p_stFmt && p->stream_index == o->iStream &&
                r3vf_bQueuePush(&o->stQueue, p))
                continue;
        }
        av_packet_free(&p);
    }
    return NULL;
}

/* Trame décodée suivante de d dans m->p_stFrame : 1, ou 0 à la fin
 * EN: Next decoded frame of d in m->p_stFrame: 1, or 0 at the end */
static int r3vf_bDecode(R3VID_Movie *m, r3vf_tdstDecoder *d)
{
    if (d->p_stCtx == NULL || d->bDone)
        return 0;
    for (;;) {
        int r = avcodec_receive_frame(d->p_stCtx, m->p_stFrame);
        AVPacket *p;
        if (r == 0)
            return 1;
        if (r != AVERROR(EAGAIN)) {        /* AVERROR_EOF, ou erreur : fin | EN: AVERROR_EOF, or error: end */
            d->bDone = 1;
            return 0;
        }
        p = r3vf_p_stNextPacket(m, d);
        if (p == NULL) {
            if (d->bFlushSent) {
                d->bDone = 1;
                return 0;
            }
            d->bFlushSent = 1;
            avcodec_send_packet(d->p_stCtx, NULL);
            continue;
        }
        avcodec_send_packet(d->p_stCtx, p);   /* données abîmées : le décodeur saute, on continue
                                               * EN: damaged data: the decoder skips, we continue */
        av_packet_free(&p);
    }
}

static AVFormatContext *r3vf_p_stOpenFile(const char *szPath)
{
    AVFormatContext *p_stFmt = NULL;
    if (avformat_open_input(&p_stFmt, szPath, NULL, NULL) < 0)
        return NULL;
    if (avformat_find_stream_info(p_stFmt, NULL) < 0) {
        avformat_close_input(&p_stFmt);
        return NULL;
    }
    return p_stFmt;
}

R3VID_Movie *R3VID_Open(const char *szVideoPath, const char *szAudioPath, int32_t lAudioTrack)
{
    R3VID_Movie *m = calloc(1, sizeof *m);
    AVFormatContext *p_stAudioFmt;
    int iVideo, iAudio = -1, n = 0;
    if (m == NULL)
        return NULL;
    av_log_set_level(getenv("R3_TRACE_VIDEO") ? AV_LOG_WARNING : AV_LOG_QUIET);
    m->stVideo.iStream = m->stAudio.iStream = -1;
    m->p_stFmt = r3vf_p_stOpenFile(szVideoPath);
    if (m->p_stFmt == NULL)
        goto fail;
    iVideo = av_find_best_stream(m->p_stFmt, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    if (iVideo < 0 || !r3vf_bOpenDecoder(&m->stVideo, m->p_stFmt, iVideo))
        goto fail;
    /* son : fichier séparé (SMIL), sinon la piste lAudioTrack du film
     * EN: sound: separate file (SMIL), else track lAudioTrack of the movie */
    for (unsigned i = 0; i < m->p_stFmt->nb_streams; i++)
        if (m->p_stFmt->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            if (n <= lAudioTrack || iAudio < 0)
                iAudio = (int)i;
            n++;
        }
    m->stInfo.ulNbAudioTracks = (uint32_t)n;
    p_stAudioFmt = m->p_stFmt;
    if (szAudioPath != NULL && (m->p_stAudioFmt = r3vf_p_stOpenFile(szAudioPath)) != NULL) {
        p_stAudioFmt = m->p_stAudioFmt;
        iAudio = av_find_best_stream(p_stAudioFmt, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
    }
    if (iAudio >= 0 && r3vf_bOpenDecoder(&m->stAudio, p_stAudioFmt, iAudio)) {
        AVChannelLayout stOut;
        AVCodecContext *c = m->stAudio.p_stCtx;
        m->stInfo.ulChannels = c->ch_layout.nb_channels >= 2 ? 2 : 1;
        m->stInfo.ulSampleRate = (uint32_t)c->sample_rate;
        av_channel_layout_default(&stOut, (int)m->stInfo.ulChannels);
        if (swr_alloc_set_opts2(&m->p_stSwr, &stOut, AV_SAMPLE_FMT_S16, c->sample_rate, &c->ch_layout, c->sample_fmt,
                                c->sample_rate, 0, NULL) < 0 || swr_init(m->p_stSwr) < 0) {
            swr_free(&m->p_stSwr);
            r3vf_vCloseDecoder(&m->stAudio);
            m->stInfo.ulSampleRate = 0;
        }
    } else
        r3vf_vCloseDecoder(&m->stAudio);
    {
        AVStream *s = m->p_stFmt->streams[iVideo];
        AVRational r = av_guess_frame_rate(m->p_stFmt, s, NULL);
        m->stInfo.ulWidth = (uint32_t)m->stVideo.p_stCtx->width;
        m->stInfo.ulHeight = (uint32_t)m->stVideo.p_stCtx->height;
        m->stInfo.dFrameRate = r.num > 0 && r.den > 0 ? av_q2d(r) : 0.0;
        {
            AVRational sar = av_guess_sample_aspect_ratio(m->p_stFmt, s, NULL);
            double dSar = sar.num > 0 && sar.den > 0 ? av_q2d(sar) : 1.0;
            m->stInfo.dAspect = m->stInfo.ulHeight ? dSar * m->stInfo.ulWidth / m->stInfo.ulHeight : 4.0 / 3.0;
        }
        m->stInfo.dDuration = m->p_stFmt->duration > 0 ? (double)m->p_stFmt->duration / AV_TIME_BASE : 0.0;
    }
    m->p_stFrame = av_frame_alloc();
    m->ulPitch = m->stInfo.ulWidth * 4;
    m->p_ucPixels = malloc((size_t)m->ulPitch * m->stInfo.ulHeight);
    if (m->p_stFrame == NULL || m->p_ucPixels == NULL || m->stInfo.ulWidth == 0)
        goto fail;
    return m;
fail:
    R3VID_Close(m);
    return NULL;
}

void R3VID_GetInfo(const R3VID_Movie *m, R3VID_Info *p_stInfo) { *p_stInfo = m->stInfo; }

int R3VID_NextFrame(R3VID_Movie *m, const uint8_t **pp_ucPixels, uint32_t *p_ulPitch, double *p_dTime)
{
    AVFrame *f = m->p_stFrame;
    int64_t llTs;
    uint8_t *a4_p_ucDst[4] = {m->p_ucPixels, NULL, NULL, NULL};
    int a4_iDstPitch[4] = {(int)m->ulPitch, 0, 0, 0};
    if (!r3vf_bDecode(m, &m->stVideo))
        return 0;
    m->p_stSws = sws_getCachedContext(m->p_stSws, f->width, f->height, (enum AVPixelFormat)f->format,
                                      (int)m->stInfo.ulWidth, (int)m->stInfo.ulHeight, AV_PIX_FMT_BGRA,
                                      SWS_BILINEAR, NULL, NULL, NULL);
    if (m->p_stSws != NULL)
        sws_scale(m->p_stSws, (const uint8_t *const *)f->data, f->linesize, 0, f->height, a4_p_ucDst, a4_iDstPitch);
    llTs = f->best_effort_timestamp;
    if (llTs != AV_NOPTS_VALUE)
        *p_dTime = (double)llTs * av_q2d(m->p_stFmt->streams[m->stVideo.iStream]->time_base);
    else
        *p_dTime = m->stInfo.dFrameRate > 0 ? (double)m->llFrameCount / m->stInfo.dFrameRate : 0.0;
    m->llFrameCount++;
    av_frame_unref(f);
    *pp_ucPixels = m->p_ucPixels;
    *p_ulPitch = m->ulPitch;
    return 1;
}

uint32_t R3VID_ReadAudio(R3VID_Movie *m, int16_t *a_wOut, uint32_t ulMaxFrames)
{
    uint32_t ulDone = 0, ulCh = m->stInfo.ulChannels;
    if (m->stAudio.p_stCtx == NULL || m->p_stSwr == NULL)
        return 0;
    while (ulDone < ulMaxFrames) {
        uint32_t n;
        if (m->ulAudioPos == m->ulAudioLen) {   /* trame suivante, convertie | EN: next frame, converted */
            AVFrame *f = m->p_stFrame;
            int iOut;
            if (!r3vf_bDecode(m, &m->stAudio))
                break;
            iOut = swr_get_out_samples(m->p_stSwr, f->nb_samples);
            if (iOut <= 0) {
                av_frame_unref(f);
                continue;
            }
            if ((uint32_t)iOut > m->ulAudioCap) {
                free(m->a_wAudio);
                m->ulAudioCap = (uint32_t)iOut;
                m->a_wAudio = malloc((size_t)m->ulAudioCap * ulCh * sizeof(int16_t));
                if (m->a_wAudio == NULL) {
                    m->ulAudioCap = 0;
                    av_frame_unref(f);
                    break;
                }
            }
            {
                uint8_t *p_ucOut = (uint8_t *)m->a_wAudio;
                iOut = swr_convert(m->p_stSwr, &p_ucOut, (int)m->ulAudioCap, (const uint8_t *const *)f->extended_data,
                                   f->nb_samples);
            }
            av_frame_unref(f);
            m->ulAudioPos = 0;
            m->ulAudioLen = iOut > 0 ? (uint32_t)iOut : 0;
            continue;
        }
        n = m->ulAudioLen - m->ulAudioPos;
        if (n > ulMaxFrames - ulDone)
            n = ulMaxFrames - ulDone;
        memcpy(a_wOut + (size_t)ulDone * ulCh, m->a_wAudio + (size_t)m->ulAudioPos * ulCh, (size_t)n * ulCh * sizeof(int16_t));
        m->ulAudioPos += n;
        ulDone += n;
    }
    return ulDone;
}

void R3VID_Close(R3VID_Movie *m)
{
    if (m == NULL)
        return;
    r3vf_vCloseDecoder(&m->stVideo);
    r3vf_vCloseDecoder(&m->stAudio);
    av_frame_free(&m->p_stFrame);
    sws_freeContext(m->p_stSws);
    swr_free(&m->p_stSwr);
    free(m->a_wAudio);
    free(m->p_ucPixels);
    if (m->p_stAudioFmt != NULL)
        avformat_close_input(&m->p_stAudioFmt);
    if (m->p_stFmt != NULL)
        avformat_close_input(&m->p_stFmt);
    free(m);
}

int R3VID_NextFrameNative(R3VID_Movie *p_stMovie, const void **pp_vData, double *p_dTime)
{
    (void)p_stMovie; (void)pp_vData; (void)p_dTime;
    return 0;                               /* images converties seulement (R3VID_NextFrame)
                                             * EN: converted frames only (R3VID_NextFrame) */
}
