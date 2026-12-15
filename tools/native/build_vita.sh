#!/bin/sh
# build_vita.sh [SORTIE] : le jeu natif pour la PS Vita (vitasdk) : SORTIE/rayman3.vpk (titre R3PORT001).
# Mêmes parties que tools/native/build.sh (macOS), avec les dorsaux de la Vita : couche système vita, hôte vita,
# rendu gxm, son R3_SOUND (sdl3 par défaut : SDL3 réduite au son, construite par build_sdl3_vita.sh ; null : silence),
# films R3_VIDEO (avplayer par défaut : SceAvPlayer, films de tools/video/convert_films.sh dans
# ux0:data/rayman3/films ; null : films sautés), chargeur aux tables ARMv7. Les _Static_assert de taille restent
# actifs : les dispositions 32 bits de l'original tiennent sur la Vita. Alias (fonctions de même code) :
# build/native_aliases.txt, passés à l'éditeur de liens GNU par --defsym.
# Données : à copier sur la console dans ux0:data/rayman3 (dossier Data du jeu Mac : GAMEDATABIN, Videos…).
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
O=${1:-$ROOT/build/vita}
VITASDK=${VITASDK:-$HOME/vitasdk}
PATH="$VITASDK/bin:$PATH"
CC=arm-vita-eabi-gcc
# Variantes (bancs d'essai côte à côte, mêmes données) : R3_TITLE (identifiant, 9 caractères), R3_TAG (nom des bilans
# de R3_BENCH : bench_<tag>.csv), R3_OPT, R3_ARCH_EXTRA (ex. -marm), R3_GLI_EXTRA (options du seul code
# d'affichage du jeu, src/gli : ex. calcul flottant libre, dont les écarts d'arrondi ne touchent que l'image)
TITLE=${R3_TITLE:-R3PORT001}
TAG=${R3_TAG:-jeu}
JOBS=${JOBS:-8}
# -O3 : banc d'essai sur la console (Wood_10, 2 076 images) 23,45 ms par image contre 23,81 en -O2 ; le mode ARM
# (-marm) était plus lent (24,63)
OPT=${R3_OPT:--O3}
R3_SOUND=${R3_SOUND:-sdl3}
R3_VIDEO=${R3_VIDEO:-avplayer}
SDL3=$ROOT/build/vita-deps/sdl3
SND_INC=""; SND_LIBS=""
if [ "$R3_SOUND" = sdl3 ]; then
    [ -f "$SDL3/lib/libSDL3.a" ] || "$ROOT/tools/native/build_sdl3_vita.sh" "$SDL3" || exit 1
    SND_INC="-I $SDL3/include"
    SND_LIBS="$SDL3/lib/libSDL3.a -lSceAudio_stub -lSceAudioIn_stub"
fi
ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard ${R3_ARCH_EXTRA:-}"
# -fno-aggressive-loop-optimizations : le code décompilé déclare des tableaux de taille 1 pour des tables plus longues
# (taille réelle dans ulNumber) ; GCC en tirait une borne de boucle (fn_bIsInFix ne regardait que le premier objet)
OPTSAFE="-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -ffp-contract=off -fno-aggressive-loop-optimizations"
GAME_FLAGS="$ARCH -c $OPT $OPTSAFE -DR3_NATIVE -funsigned-char -fno-builtin -w -I $ROOT/src"
PORT_FLAGS="$ARCH -c $OPT $OPTSAFE -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -I $ROOT/port $SND_INC -DR3_BUILD_TAG=\"$TAG\" -DR3_RENDER_MT_BUILD=1"
rm -rf "$O"; mkdir -p "$O/obj"
: > "$O/compile.log"

# une ligne par fichier : drapeaux (jeu, colle, portage, chargeur), source, objet
{
    for f in "$ROOT"/src/*/*.c; do
        rel=${f#$ROOT/}; echo "jeu $f $O/obj/$(echo "$rel" | tr / _).o"
    done
    for f in "$ROOT"/port/glue/*.c; do
        echo "colle $f $O/obj/port_glue_$(basename "$f").o"
    done
    for f in "$ROOT"/port/*.c "$ROOT"/port/sys/vita/*.c "$ROOT"/port/host/vita/*.c "$ROOT"/port/render/common/*.c \
             "$ROOT"/port/sound/"$R3_SOUND"/*.c "$ROOT"/port/video/common/*.c \
             "$ROOT"/port/video/"$R3_VIDEO"/*.c; do
        echo "portage $f $O/obj/port_$(basename "$(dirname "$f")")_$(basename "$f").o"
    done
    for f in "$ROOT"/port/render/gxm/*.c; do   # dorsal renommé derrière le fil de rendu (r3_render_mt.c)
        echo "rendu $f $O/obj/port_gxm_$(basename "$f").o"
    done
    for f in "$ROOT"/port/loader/r3_loader.c "$ROOT"/port/loader/r3_loader_rules.c "$ROOT"/port/loader/r3_loader_tables_armv7.c; do
        echo "chargeur $f $O/obj/port_loader_$(basename "$f").o"
    done
} > "$O/files.txt"

R3_GLI_EXTRA=${R3_GLI_EXTRA:-}
export CC GAME_FLAGS PORT_FLAGS ARCH OPT ROOT O R3_GLI_EXTRA
xargs -P "$JOBS" -L 1 sh -c '
    case "$0" in
        jeu) case "$1" in */src/gli/*) $CC $GAME_FLAGS $R3_GLI_EXTRA "$1" -o "$2" ;; *) $CC $GAME_FLAGS "$1" -o "$2" ;; esac ;;
        colle) $CC $GAME_FLAGS "$1" -o "$2" ;;
        portage) $CC $PORT_FLAGS "$1" -o "$2" ;;
        rendu) $CC $PORT_FLAGS -include "$ROOT/port/render/common/r3_render_backend.h" "$1" -o "$2" ;;
        chargeur) $CC $ARCH -c -O2 -Wall -Wextra -I "$ROOT/port/loader" "$1" -o "$2" ;;
    esac > "$2.log" 2>&1 || echo "ÉCHEC $1"
' < "$O/files.txt" > "$O/failures.txt"
cat "$O"/obj/*.log >> "$O/compile.log" 2>/dev/null; rm -f "$O"/obj/*.log
echo "compilation : $(grep -c ÉCHEC "$O/failures.txt") échec(s) sur $(wc -l < "$O/files.txt" | tr -d ' ') fichiers"
[ -s "$O/failures.txt" ] && { head -5 "$O/failures.txt"; exit 1; }

DEFSYM=$(awk '{printf " -Wl,--defsym,%s=%s", $1, $2}' "$ROOT/build/native_aliases.txt")
VID_LIBS=""
[ "$R3_VIDEO" = avplayer ] && VID_LIBS="-lSceAvPlayer_stub -lSceSysmodule_stub"
LIBS="$VID_LIBS -lpng -ljpeg -lz -lm -lSceGxm_stub -lSceDisplay_stub -lSceShaccCg_stub_weak -lSceCtrl_stub -lScePower_stub \
      -lSceRtc_stub -lSceAppMgr_stub -lSceLibKernel_stub"
rm -f "$O/obj/zz_pad_segment.o"           # bourrage d'une construction précédente (plus bas)
# shellcheck disable=SC2086
$CC $ARCH -Wl,-q -Wl,--wrap=_write_r "$O"/obj/*.o $DEFSYM $SND_LIBS $LIBS -o "$O/rayman3.elf" 2> "$O/link.log" \
    || { echo "édition de liens : échec ($O/link.log)"; grep -o "undefined reference to \`[^']*'" "$O/link.log" | sort | uniq -c | sort -rn | head -20; exit 1; }
echo "édition de liens réussie"
# vita-elf-create ajoute ses tables (quelques Ko) à la fin du segment de code : si les données commencent trop près
# (page suivante), il échoue (« segment 1 overlaps »). Écart sous 4 Ko : nouvelle édition avec un bourrage dans
# .rodata qui fait passer la fin du code au-delà de la frontière de page (écart presque d'une page ensuite).
GAP=$(arm-vita-eabi-readelf -lW "$O/rayman3.elf" | python3 -c '
import sys
l = [x.split() for x in sys.stdin if x.split()[:1] == ["LOAD"]]
print(int(l[1][2], 16) - (int(l[0][2], 16) + int(l[0][5], 16)))')
set -- $GAP
if [ "${1:-0}" -lt 4096 ]; then
    PAD=$(($1 + 64))
    printf 'const char r3_a_cVitaSegmentPad[%d] __attribute__((used)) = {1};\n' "$PAD" > "$O/obj/pad_segment.c"
    $CC $ARCH -c "$O/obj/pad_segment.c" -o "$O/obj/zz_pad_segment.o"
    # shellcheck disable=SC2086
    $CC $ARCH -Wl,-q -Wl,--wrap=_write_r "$O"/obj/*.o $DEFSYM $SND_LIBS $LIBS -o "$O/rayman3.elf" 2> "$O/link.log" \
        || { echo "édition de liens (bourrage) : échec ($O/link.log)"; exit 1; }
    echo "bourrage de $PAD octets en fin de code (écart de $1 octets avant les données)"
fi
rm -f "$O/obj/pad_segment.c"
vita-elf-create "$O/rayman3.elf" "$O/rayman3.velf" > "$O/velf.log" 2>&1 || { echo "vita-elf-create : échec"; tail -5 "$O/velf.log"; exit 1; }
vita-make-fself -s "$O/rayman3.velf" "$O/eboot.bin" >/dev/null
# ATTRIBUTE2=12 : mémoire principale étendue (tas de 192 Mo + GXM)
NAME="Rayman 3 (portage)"
[ "$TAG" != jeu ] && NAME="Rayman 3 ($TAG)"
vita-mksfoex -s TITLE_ID=$TITLE -d ATTRIBUTE2=12 "$NAME" "$O/param.sfo"
vita-pack-vpk -s "$O/param.sfo" -b "$O/eboot.bin" "$O/rayman3.vpk" >/dev/null
echo "$O/rayman3.vpk ($TITLE, $(($(wc -c < "$O/rayman3.vpk") / 1024)) Ko)"
