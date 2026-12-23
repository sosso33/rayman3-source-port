/*
 * port/video/null/r3_video_null.c — dorsal sans décodage de la couche vidéo (port/video/r3_video.h) : aucun film ne
 * s'ouvre, le lecteur les tient pour joués.
 * EN: port/video/null/r3_video_null.c — backend without decoding of the video layer (port/video/r3_video.h): no
 * movie
 * opens, the player treats them as played.
 */
#include "../r3_video.h"

#include <stddef.h>

R3VID_Movie *R3VID_Open(const char *szVideoPath, const char *szAudioPath, int32_t lAudioTrack)
{
    (void)szVideoPath; (void)szAudioPath; (void)lAudioTrack;
    return NULL;
}
void R3VID_GetInfo(const R3VID_Movie *p_stMovie, R3VID_Info *p_stInfo) { (void)p_stMovie; (void)p_stInfo; }
int R3VID_NextFrame(R3VID_Movie *p_stMovie, const uint8_t **pp_ucPixels, uint32_t *p_ulPitch, double *p_dTime)
{
    (void)p_stMovie; (void)pp_ucPixels; (void)p_ulPitch; (void)p_dTime;
    return 0;
}
uint32_t R3VID_ReadAudio(R3VID_Movie *p_stMovie, int16_t *a_wOut, uint32_t ulMaxFrames)
{
    (void)p_stMovie; (void)a_wOut; (void)ulMaxFrames;
    return 0;
}
void R3VID_Close(R3VID_Movie *p_stMovie) { (void)p_stMovie; }

int R3VID_NextFrameNative(R3VID_Movie *p_stMovie, const void **pp_vData, double *p_dTime)
{
    (void)p_stMovie; (void)pp_vData; (void)p_dTime;
    return 0;                               /* images converties seulement (R3VID_NextFrame)
                                             * EN: converted frames only (R3VID_NextFrame) */
}
