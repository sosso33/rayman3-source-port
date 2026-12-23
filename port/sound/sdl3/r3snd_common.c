/*
 * port/sound/sdl3/r3snd_common.c — partie commune des dorsals (port/sound/common/) compilée avec ce dorsal :
 * tools/native/build.sh ne compile que port/sound/<R3_SOUND>/ (fichiers .c). Si la construction compile un jour
 * les .c de port/sound/common/ à part, définir R3SND_COMMON_SEPARATE pour ne pas les compiler deux fois.
 *
 * EN: port/sound/sdl3/r3snd_common.c — common part of the backends (port/sound/common/) compiled with this backend:
 * tools/native/build.sh only compiles port/sound/<R3_SOUND>/ (.c files). If the build some day compiles
 * the .c files of port/sound/common/ separately, define R3SND_COMMON_SEPARATE to avoid compiling them twice.
 */
#ifndef R3SND_COMMON_SEPARATE
#include "../common/r3snd_bank.c"
#include "../common/r3snd_dec.c"
#include "../common/r3snd_res.c"
#include "../common/r3snd_theme.c"
#endif
