#!/bin/sh
# build.sh [SORTIE] : squelette natif. Compile tout src/ pour arm64 (macOS) puis tente l'édition de liens ; classe
# les symboles manquants (tools/native/inventory.py → build/native_inventory.tsv, build/native_missing_functions.tsv).
# Globales : définies dans les blocs « #ifdef R3_NATIVE » écrits par tools/native/gen_globals.py --apply.
# Fonctions de même code qu'une fonction écrite : alias (tools/native/gen_aliases.py).
# Les _Static_assert de taille (dispositions 32 bits figées) sont neutralisés ici seulement : leur liste est écrite
# dans SORTIE/static_sizes.txt.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
O=${1:-${TMPDIR:-/tmp}/r3_native}
CC=${CC:-/opt/homebrew/opt/llvm/bin/clang}
# Optimisation : R3_OPT (défaut -O2 ; R3_OPT=-O0 pour le débogage). Avec -O1/-O2, garde-fous pour un code décompilé : pas d'aliasing strict (vues
# et mots relus sous d'autres types), débordement signé défini comme sur PowerPC (-fwrapv), tests de pointeur nul
# gardés, pas de contraction flottante (les FMA de l'original sont explicites : R3_FMA).
OPT=${R3_OPT:--O2}
OPTSAFE="-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -ffp-contract=off"
FLAGS="--target=arm64-apple-macos11 -c $OPT $OPTSAFE -DR3_NATIVE -funsigned-char -fno-builtin -w -I $ROOT/src -I/opt/homebrew/opt/jpeg-turbo/include"
rm -rf "$O"; mkdir -p "$O/obj"
for f in "$ROOT"/src/*/*.c; do
    $CC $FLAGS "$f" -fsyntax-only 2>>"$O/sizes.log" >/dev/null
done
grep -o "requirement 'sizeof(struct [A-Za-z_0-9]*) == [0-9]*'" "$O/sizes.log" | sort -u > "$O/static_sizes.txt"
fail=0
for f in "$ROOT"/src/*/*.c; do
    rel=${f#$ROOT/}
    $CC $FLAGS '-D_Static_assert(a,b)=' "$f" -o "$O/obj/$(echo "$rel" | tr / _).o" 2>>"$O/compile.log" || fail=$((fail+1))
done
# couche du portage (port/) : compilée avec les avertissements
# colle côté jeu (port/glue/ : compilée comme src/, avec les en-têtes du jeu)
for f in "$ROOT"/port/glue/*.c; do
    [ -f "$f" ] || continue
    $CC $FLAGS '-D_Static_assert(a,b)=' "$f" -o "$O/obj/port_glue_$(basename "$f").o" 2>>"$O/compile.log" || fail=$((fail+1))
done
# dorsal de la couche système (port/sys/<R3_SYS>/ : fils, verrous, temps) ; posix par défaut
R3_SYS=${R3_SYS:-posix}
# dorsal de l'hôte (port/host/<R3_HOST>/ : fenêtre et entrées) ; SDL3 par défaut
R3_HOST=${R3_HOST:-sdl3}
HOST_CFLAGS="-I/opt/homebrew/opt/sdl3/include"
# dorsal de rendu (port/render/<R3_RENDER>/) ; vulkan par défaut (null : rien n'est dessiné). Un dorsal peut avoir
# un port/render/<R3_RENDER>/build.sh, lu ici : nuanceurs, RENDER_CFLAGS, RENDER_LIBS.
R3_RENDER=${R3_RENDER:-vulkan}
RENDER_CFLAGS=""; RENDER_LIBS=""
[ -f "$ROOT/port/render/$R3_RENDER/build.sh" ] && . "$ROOT/port/render/$R3_RENDER/build.sh"
# dorsal de son (port/sound/<R3_SOUND>/) ; null par défaut (silence, état des voix tenu)
R3_SOUND=${R3_SOUND:-null}
# dorsal de décodage des films (port/video/<R3_VIDEO>/) ; ffmpeg si ses en-têtes sont là, sinon null (films sautés)
FFMPEG=${R3_FFMPEG_PREFIX:-/opt/homebrew}
if [ -z "${R3_VIDEO:-}" ]; then
    if [ -f "$FFMPEG/include/libavformat/avformat.h" ]; then R3_VIDEO=ffmpeg; else R3_VIDEO=null; fi
fi
VIDEO_CFLAGS=""; VIDEO_LIBS=""
if [ "$R3_VIDEO" = ffmpeg ]; then
    VIDEO_CFLAGS="-I$FFMPEG/include"
    VIDEO_LIBS="-L$FFMPEG/lib -lavformat -lavcodec -lswscale -lswresample -lavutil"
fi
for f in "$ROOT"/port/*.c "$ROOT"/port/sys/"$R3_SYS"/*.c "$ROOT"/port/host/"$R3_HOST"/*.c \
         "$ROOT"/port/render/common/*.c "$ROOT"/port/render/"$R3_RENDER"/*.c "$ROOT"/port/sound/"$R3_SOUND"/*.c \
         "$ROOT"/port/video/common/*.c "$ROOT"/port/video/"$R3_VIDEO"/*.c; do
    [ -f "$f" ] || continue
    $CC --target=arm64-apple-macos11 -c $OPT $OPTSAFE -Wall -Wextra -I "$ROOT/port" $HOST_CFLAGS $RENDER_CFLAGS $VIDEO_CFLAGS "$f" \
        -o "$O/obj/port_$(basename "$(dirname "$f")")_$(basename "$f").o" 2>>"$O/compile.log" || fail=$((fail+1))
done
# chargeur natif des zones (port/loader/ : bibliothèque C standard) ; tables de la cible (arm64 ici)
R3_LOADER_TARGET=${R3_LOADER_TARGET:-arm64}
for f in "$ROOT"/port/loader/r3_loader.c "$ROOT"/port/loader/r3_loader_rules.c \
         "$ROOT/port/loader/r3_loader_tables_$R3_LOADER_TARGET.c"; do
    $CC --target=arm64-apple-macos11 -c -O2 -Wall -Wextra -I "$ROOT/port/loader" "$f" \
        -o "$O/obj/port_loader_$(basename "$f").o" 2>>"$O/compile.log" || fail=$((fail+1))
done
LIBS="/opt/homebrew/opt/libpng/lib/libpng16.a /opt/homebrew/opt/jpeg-turbo/lib/libjpeg.a -lz -L/opt/homebrew/opt/sdl3/lib -lSDL3 $RENDER_LIBS $VIDEO_LIBS"
echo "compilation : $fail échec(s) ; tailles 32 bits figées : $(wc -l < "$O/static_sizes.txt" | tr -d ' ')"
# premier essai sans alias : la liste des non-définis sert à choisir les alias (tools/native/gen_aliases.py)
$CC --target=arm64-apple-macos11 "$O"/obj/*.o $LIBS -o "$O/r3" 2> "$O/link0.log"
python3 "$ROOT/tools/native/gen_aliases.py" "$O/link0.log"
ALIASES=$(awk '{printf " -Wl,-alias,_%s,_%s", $2, $1}' "$ROOT/build/native_aliases.txt")
# shellcheck disable=SC2086
$CC --target=arm64-apple-macos11 "$O"/obj/*.o $ALIASES $LIBS -o "$O/r3" 2> "$O/link.log" && echo "édition de liens réussie"
python3 "$ROOT/tools/native/inventory.py" "$O/link.log"
# Globales nouvellement manquantes (une fonction écrite depuis la dernière génération en déclare) : on régénère
# les définitions natives (tools/native/gen_globals.py --apply) et on reconstruit, une seule fois.
if [ -z "${R3_BUILD_PASS:-}" ] && grep -q '^globale	' "$ROOT/build/native_inventory.tsv"; then
    echo "globales manquantes : génération, puis seconde passe"
    python3 "$ROOT/tools/native/gen_globals.py" --apply | head -1
    R3_BUILD_PASS=2 exec "$0" "$O"
fi
