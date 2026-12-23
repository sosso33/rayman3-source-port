/*
 * port/video/r3_video.h — couche vidéo du portage : décodage des films du jeu, et leur lecteur.
 *
 * Le jeu joue ses films par CQuickTimeUtilities::PlayMovie (portage Mac, src/vid/vid_play_v14.c), qui rend la main
 * quand le film est fini ou interrompu. Le portage la sert par R3MOV_Play (port/video/common/r3_movie.c : lecteur
 * commun, qui affiche par port/render/r3_render.h et fait entendre par port/sound/r3_sound.h) ; le décodage passe
 * par cette interface, dont chaque plate-forme fournit un dorsal (port/video/<R3_VIDEO>/, tools/native/build.sh) :
 *   ffmpeg : libavformat/libavcodec (MPEG-4 et Sorenson des .mov/.mp4 Mac, AAC, MP3, Bink des .bik PC) ;
 *   null   : aucun film (R3VID_Open rend NULL : le film est tenu pour joué).
 * Aucun code hors d'un dorsal n'appelle une bibliothèque de décodage.
 *
 * Contrat du décodeur :
 *   - R3VID_Open ouvre un film (chemin de l'hôte) et, facultativement, un fichier de son séparé qui remplace le son du
 *     film (SMIL des vidéos Mac : image .mov, son .mp3 par langue) ; lAudioTrack choisit la piste de son parmi celles
 *     du fichier (Bink PC : une piste par langue), ramenée à la dernière si elle n'existe pas ;
 *   - les images sortent en B8G8R8A8 (octets B, G, R, A), à la taille du film, dans l'ordre d'affichage, avec leur
 *     date en secondes ; le pointeur rendu reste valable jusqu'à l'appel suivant ;
 *   - le son sort en 16 bits signés entrelacés, à la fréquence et au nombre de voies (1 ou 2) annoncés par
 *     R3VID_GetInfo, à la suite depuis le début du film ;
 *   - un appelant peut tirer images et son dans n'importe quel ordre (le dorsal range les paquets lus d'avance).
 *
 * EN: port/video/r3_video.h — video layer of the port: decoding of the game's movies, and their player.
 *
 * The game plays its movies through CQuickTimeUtilities::PlayMovie (Mac port, src/vid/vid_play_v14.c), which
 * returns when the movie is finished or interrupted. The port serves it with R3MOV_Play
 * (port/video/common/r3_movie.c: common player, which displays through port/render/r3_render.h and is heard
 * through port/sound/r3_sound.h); decoding goes through this interface, for which each platform provides a
 * backend (port/video/<R3_VIDEO>/, tools/native/build.sh):
 *   ffmpeg : libavformat/libavcodec (MPEG-4 and Sorenson of the Mac .mov/.mp4, AAC, MP3, Bink of the PC .bik);
 *   null   : no movie (R3VID_Open returns NULL: the movie is treated as played).
 * No code outside a backend calls a decoding library.
 *
 * Decoder contract:
 *   - R3VID_Open opens a movie (host path) and, optionally, a separate sound file that replaces the movie's
 *     sound (SMIL of the Mac videos: .mov picture, one .mp3 sound per language); lAudioTrack chooses the sound
 *     track among those of the file (PC Bink: one track per language), clamped to the last if it does not exist;
 *   - frames come out in B8G8R8A8 (bytes B, G, R, A), at the movie's size, in display order, with their
 *     timestamp in seconds; the returned pointer stays valid until the next call;
 *   - sound comes out as interleaved signed 16-bit, at the rate and channel count (1 or 2) announced by
 *     R3VID_GetInfo, continuously from the start of the movie;
 *   - a caller may pull pictures and sound in any order (the backend stores the packets read ahead).
 */
#ifndef R3_VIDEO_H
#define R3_VIDEO_H

#include <stdint.h>

typedef struct R3VID_Movie R3VID_Movie;

typedef struct R3VID_Info {
    uint32_t ulWidth, ulHeight;     /* taille des images décodées | EN: size of the decoded frames */
    double dAspect;                 /* largeur / hauteur à l'affichage (forme des points comprise)
                                     * EN: width / height on display (pixel shape included) */
    double dFrameRate;              /* images par seconde (0 : inconnue) | EN: frames per second (0: unknown) */
    double dDuration;               /* secondes (0 : inconnue) | EN: seconds (0: unknown) */
    uint32_t ulSampleRate;          /* 0 : pas de son | EN: 0: no sound */
    uint32_t ulChannels;            /* 1 ou 2 | EN: 1 or 2 */
    uint32_t ulNbAudioTracks;       /* pistes de son du fichier de l'image | EN: sound tracks of the picture file */
    uint32_t bNativeNV12;           /* R3VID_NextFrameNative rend des images NV12 lisibles par le GPU (Vita)
                                     * EN: R3VID_NextFrameNative returns NV12 frames readable by the GPU (Vita) */
} R3VID_Info;

R3VID_Movie *R3VID_Open(const char *szVideoPath, const char *szAudioPath, int32_t lAudioTrack);
void R3VID_GetInfo(const R3VID_Movie *p_stMovie, R3VID_Info *p_stInfo);
/* Image suivante : 1 et *pp_ucPixels (B8G8R8A8, *p_ulPitch octets par ligne), *p_dTime ; 0 à la fin du film
 * EN: Next frame: 1 and *pp_ucPixels (B8G8R8A8, *p_ulPitch bytes per row), *p_dTime; 0 at the end of the movie */
int R3VID_NextFrame(R3VID_Movie *p_stMovie, const uint8_t **pp_ucPixels, uint32_t *p_ulPitch, double *p_dTime);
/* Image suivante sans conversion (bNativeNV12) : *pp_vData pour R3REN_TextureSetExternal (R3REN_FMT_NV12), valable
 * jusqu'à quelques images plus loin ; 0 à la fin du film ou si le dorsal n'en a pas
 * EN: Next frame without conversion (bNativeNV12): *pp_vData for R3REN_TextureSetExternal (R3REN_FMT_NV12), valid
 * until a few frames later; 0 at the end of the movie or if the backend has none */
int R3VID_NextFrameNative(R3VID_Movie *p_stMovie, const void **pp_vData, double *p_dTime);
/* Son suivant : jusqu'à ulMaxFrames images de son dans a_wOut ; rend le nombre écrit (0 à la fin du son)
 * EN: Next sound: up to ulMaxFrames sound frames into a_wOut; returns the number written (0 at the end of the sound) */
uint32_t R3VID_ReadAudio(R3VID_Movie *p_stMovie, int16_t *a_wOut, uint32_t ulMaxFrames);
void R3VID_Close(R3VID_Movie *p_stMovie);

/* ---- Lecteur (port/video/common/r3_movie.c) ----
 * Joue le film szHostPath (.mov, .mp4, .smil, .bik) dans la fenêtre du jeu, au centre et à sa forme (4:3 pour les
 * images plus hautes que larges : Bink PC 320×400, étirées en 4:3 par la version PC), jusqu'à sa fin, ou
 * jusqu'à ce que p_fnStop rende vrai (bSkippable : appelée à chaque image, une fois toutes les touches relâchées),
 * ou jusqu'à la fermeture de la fenêtre. Rend 1 si le film a été lu (même interrompu), 0 s'il n'a pas pu l'être.
 *
 * EN: ---- Player (port/video/common/r3_movie.c) ----
 * Plays the movie szHostPath (.mov, .mp4, .smil, .bik) in the game window, centered and in its own shape (4:3 for
 * pictures taller than wide: PC Bink 320×400, stretched to 4:3 by the PC version), until its end, or
 * until p_fnStop returns true (bSkippable: called every frame, once all keys are released),
 * or until the window is closed. Returns 1 if the movie was played (even interrupted), 0 if it could not be. */
int R3MOV_Play(const char *szHostPath, int bSkippable, uint8_t (*p_fnStop)(void));
/* Données PC : vrai si un film Mac absent (szHostPath : .mov, .mp4 ou « nom_N.smil ») a un .bik de même nom qui le
 * remplace (dossier des vidéos PC, à côté, ou « videos » d'une installation PC) ; R3MOV_Play le jouera.
 * EN: PC data: true if a missing Mac movie (szHostPath: .mov, .mp4 or "name_N.smil") has a .bik of the same name
 * that
 * replaces it (PC video folder, next to it, or "videos" of a PC installation); R3MOV_Play will play it. */
int R3MOV_bPcStandIn(const char *szHostPath);

/* Services que le lecteur demande à l'émulation de Direct3D (port/glue/d3d8.c) : affichage hors du jeu.
 * Begin : cible = tampon arrière, fenêtre de dessin entière ; rend sa taille. End : état du jeu remis.
 * EN: Services the player asks of the Direct3D emulation (port/glue/d3d8.c): display outside the game.
 * Begin: target = back buffer, whole viewport; returns its size. End: game state restored. */
void R3D_vBeginExternalDisplay(uint32_t *p_ulWidth, uint32_t *p_ulHeight);
void R3D_vEndExternalDisplay(void);
/* Colle du son (port/glue/snd.c) : volume des films en dB (réglage « bruitages » du jeu), valeur brute du jeu
 * EN: Sound glue (port/glue/snd.c): movie volume in dB (the game's "effects" setting), raw game value */
float R3GLUE_xVideoVolumeDb(uint32_t *p_ulRaw);

#endif
