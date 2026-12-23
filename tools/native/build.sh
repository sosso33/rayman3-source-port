#!/bin/sh
# build.sh [SORTIE] : jeu natif pour macOS → SORTIE/r3 (défaut : ${TMPDIR}/r3_native). Entrée simple : ./build.sh macos.
# Compile src/ et port/ en parallèle, puis lie. Rien d'autre que le dépôt et les paquets Homebrew n'est nécessaire.
#   JOBS=N           compilations en parallèle (défaut : nombre de cœurs)
#   R3_OPT=-O0       optimisation (défaut -O2)
#   R3_ARCH=…        arm64 ou x86_64 (défaut : la machine). Mac Intel : tools/native/build_macos_intel.sh
#   R3_LDFLAGS=…     options ajoutées à l'édition de liens
#   R3_SYS, R3_HOST, R3_RENDER, R3_SOUND, R3_VIDEO : dorsal de chaque couche (dossiers de port/<couche>/)
#   R3_REGEN=1       mainteneurs : régénère alias et globales manquantes d'après l'exécutable d'origine. MODIFIE src/.
#   R3_SIZES=1       écrit SORTIE/static_sizes.txt (dispositions 32 bits figées, neutralisées en 64 bits)
# EN: build.sh [OUTPUT]: native game for macOS → OUTPUT/r3 (default: ${TMPDIR}/r3_native). Simple entry: ./build.sh macos.
# Compiles src/ and port/ in parallel, then links. Needs nothing but the repository and Homebrew packages.
#   JOBS=N           parallel compilations (default: number of cores)
#   R3_OPT=-O0       optimization (default -O2)
#   R3_ARCH=…        arm64 or x86_64 (default: this machine). Intel Mac: tools/native/build_macos_intel.sh
#   R3_LDFLAGS=…     options added to the link
#   R3_SYS, R3_HOST, R3_RENDER, R3_SOUND, R3_VIDEO: backend of each layer (folders of port/<layer>/)
#   R3_REGEN=1       maintainers: regenerates aliases and missing globals from the original executable. MODIFIES src/.
#   R3_SIZES=1       writes OUTPUT/static_sizes.txt (frozen 32-bit layouts, neutralized in 64-bit)
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
O=${1:-${TMPDIR:-/tmp}/r3_native}
mkdir -p "$O/obj" || exit 1
O=$(cd "$O" && pwd)
case "$ROOT$O" in *' '*) echo "error: the repository and output paths must not contain spaces ($ROOT, $O)"; exit 1 ;; esac
cd "$ROOT" || exit 1
BREW=${HOMEBREW_PREFIX:-$(brew --prefix 2>/dev/null || echo /opt/homebrew)}
CC=${CC:-$BREW/opt/llvm/bin/clang}
command -v "$CC" >/dev/null 2>&1 || { echo "error: compiler not found: $CC (./build.sh deps)"; exit 1; }
R3_ARCH=${R3_ARCH:-$(uname -m)}
JOBS=${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || echo 4)}
TARGET="--target=$R3_ARCH-apple-macos11"
# Garde-fous pour un code décompilé : pas d'aliasing strict (vues et mots relus sous d'autres types), débordement
# signé défini comme sur PowerPC (-fwrapv), tests de pointeur nul gardés, pas de contraction flottante (les FMA de
# l'original sont explicites : R3_FMA).
# EN: Safeguards for decompiled code: no strict aliasing (views and words reread under other types), signed overflow
# defined as on PowerPC (-fwrapv), null-pointer tests kept, no floating-point contraction (the original's FMAs are
# explicit: R3_FMA).
SAFE="-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -ffp-contract=off"
OPT=${R3_OPT:--O2}

# dorsal de la couche système (port/sys/<R3_SYS>/ : fils, verrous, temps) ; posix par défaut
# dorsal de l'hôte (port/host/<R3_HOST>/ : fenêtre et entrées) ; SDL3 par défaut
# dorsal de rendu (port/render/<R3_RENDER>/) ; vulkan par défaut (null : rien n'est dessiné). Un dorsal peut avoir
# un port/render/<R3_RENDER>/build.sh, lu ici : nuanceurs, RENDER_CFLAGS, RENDER_LIBS.
# dorsal de son (port/sound/<R3_SOUND>/) ; sdl3 par défaut (null : silence, état des voix tenu)
# dorsal de décodage des films (port/video/<R3_VIDEO>/) ; ffmpeg si ses en-têtes sont là, sinon null (films sautés)
# EN: system layer backend (port/sys/<R3_SYS>/: threads, locks, time); posix by default
# host backend (port/host/<R3_HOST>/: window and input); SDL3 by default
# render backend (port/render/<R3_RENDER>/); vulkan by default (null: nothing is drawn). A backend may have a
# port/render/<R3_RENDER>/build.sh, sourced here: shaders, RENDER_CFLAGS, RENDER_LIBS.
# sound backend (port/sound/<R3_SOUND>/); sdl3 by default (null: silence, voice state kept)
# movie decoding backend (port/video/<R3_VIDEO>/); ffmpeg if its headers are present, otherwise null (movies skipped)
R3_SYS=${R3_SYS:-posix} R3_HOST=${R3_HOST:-sdl3} R3_RENDER=${R3_RENDER:-vulkan} R3_SOUND=${R3_SOUND:-sdl3}
FFMPEG=${R3_FFMPEG_PREFIX:-$BREW}
if [ -z "${R3_VIDEO:-}" ]; then
    if [ -f "$FFMPEG/include/libavformat/avformat.h" ]; then R3_VIDEO=ffmpeg; else R3_VIDEO=null; fi
fi
find "$O/obj" -name '*.o' -delete; rm -f "$O/r3"
: > "$O/compile.log"
RENDER_CFLAGS=""; RENDER_LIBS=""; VIDEO_CFLAGS=""; VIDEO_LIBS=""; fail=0
VK_PREFIX=${VK_PREFIX:-$BREW/opt}
[ -f "port/render/$R3_RENDER/build.sh" ] && . "port/render/$R3_RENDER/build.sh"
[ "$fail" = 0 ] || { echo "shaders: $fail failure(s)"; tail -20 "$O/compile.log"; exit 1; }
if [ "$R3_VIDEO" = ffmpeg ]; then
    VIDEO_CFLAGS="-I$FFMPEG/include"
    VIDEO_LIBS="-L$FFMPEG/lib -lavformat -lavcodec -lswscale -lswresample -lavutil"
fi

# game : src/ et la colle côté jeu (port/glue/ : compilée comme src/, avec les en-têtes du jeu)
# port : couche du portage (port/), compilée avec les avertissements
# loader : chargeur natif des zones (port/loader/ : bibliothèque C standard) ; tables de la cible
# Les _Static_assert de taille (dispositions 32 bits figées) sont neutralisés ici seulement (R3_SIZES=1 les liste).
# EN: game: src/ and the game-side glue (port/glue/: compiled like src/, with the game headers)
# port: port layer (port/), compiled with warnings
# loader: native zone loader (port/loader/: standard C library); tables of the target
# The size _Static_asserts (frozen 32-bit layouts) are neutralized here only (R3_SIZES=1 lists them).
GAME_FLAGS="$TARGET -c $OPT $SAFE -DR3_NATIVE -funsigned-char -fno-builtin -w -I src -I$BREW/opt/jpeg-turbo/include"
PORT_FLAGS="$TARGET -c $OPT $SAFE -Wall -Wextra -I port -I$BREW/opt/sdl3/include $RENDER_CFLAGS $VIDEO_CFLAGS"
LOADER_FLAGS="$TARGET -c -O2 -Wall -Wextra -I port/loader"
{
    for f in src/*/*.c port/glue/*.c; do echo "game $f"; done
    for f in port/*.c port/sys/"$R3_SYS"/*.c port/host/"$R3_HOST"/*.c port/render/common/*.c \
             port/render/"$R3_RENDER"/*.c port/sound/"$R3_SOUND"/*.c port/video/common/*.c \
             port/video/"$R3_VIDEO"/*.c; do
        [ -f "$f" ] && echo "port $f"
    done
    for f in r3_loader r3_loader_rules "r3_loader_tables_${R3_LOADER_TARGET:-$R3_ARCH}"; do
        echo "loader port/loader/$f.c"
    done
} > "$O/files.txt"
if [ -n "${R3_SIZES:-}" ]; then
    for f in src/*/*.c; do $CC $GAME_FLAGS "$f" -fsyntax-only 2>&1; done > "$O/sizes.log"
    grep -o "requirement 'sizeof(struct [A-Za-z_0-9]*) == [0-9]*'" "$O/sizes.log" | sort -u > "$O/static_sizes.txt"
fi
export CC GAME_FLAGS PORT_FLAGS LOADER_FLAGS O
# shellcheck disable=SC2016
xargs -P "$JOBS" -n 2 sh -c '
    o="$O/obj/$(echo "$1" | tr / _).o"
    case "$0" in
        game)   $CC $GAME_FLAGS "-D_Static_assert(a,b)=" "$1" -o "$o" ;;
        port)   $CC $PORT_FLAGS "$1" -o "$o" ;;
        loader) $CC $LOADER_FLAGS "$1" -o "$o" ;;
    esac > "$o.log" 2>&1 || echo "$1"
' < "$O/files.txt" > "$O/failures.txt"
cat "$O"/obj/*.log >> "$O/compile.log"; rm -f "$O"/obj/*.log
echo "compiled $(wc -l < "$O/files.txt" | tr -d ' ') files, $(wc -l < "$O/failures.txt" | tr -d ' ') failure(s)"
[ -s "$O/failures.txt" ] && { cat "$O/failures.txt"; echo "details: $O/compile.log"; exit 1; }

LIBS="$BREW/opt/libpng/lib/libpng16.a $BREW/opt/jpeg-turbo/lib/libjpeg.a -lz -L$BREW/opt/sdl3/lib -lSDL3 $RENDER_LIBS $VIDEO_LIBS"
# Globales : définies dans les blocs « #ifdef R3_NATIVE » écrits par tools/native/gen_globals.py --apply.
# EN: Globals: defined in the "#ifdef R3_NATIVE" blocks written by tools/native/gen_globals.py --apply.
# Fonctions de l'original au code identique : écrites une fois en C, les autres noms sont des alias.
# EN: Functions of the original with identical code: written once in C, the other names are aliases.
if [ -n "${R3_REGEN:-}" ]; then
    # premier essai sans alias : la liste des non-définis sert à choisir les alias (tools/native/gen_aliases.py)
    # EN: first try without aliases: the list of undefined symbols is used to pick them (tools/native/gen_aliases.py)
    $CC $TARGET "$O"/obj/*.o $LIBS -o "$O/r3" 2> "$O/link0.log"
    python3 tools/native/gen_aliases.py "$O/link0.log" || exit 1
fi
ALIASES=$(awk '!/^#/ {printf " -Wl,-alias,_%s,_%s", $2, $1}' tools/native/aliases.txt)
# shellcheck disable=SC2086
if $CC $TARGET "$O"/obj/*.o $ALIASES ${R3_LDFLAGS:-} $LIBS -o "$O/r3" 2> "$O/link.log"; then
    echo "linked: $O/r3 ($R3_ARCH; render $R3_RENDER, sound $R3_SOUND, video $R3_VIDEO)"
    exit 0
fi
echo "link failed: $O/link.log"; grep '", referenced from' "$O/link.log" | head -20
# Avec l'environnement du banc (docs/decompilation.md) : classe les symboles manquants (tools/native/inventory.py →
# build/native_inventory.tsv, build/native_missing_functions.tsv).
# EN: With the test bench environment (docs/decompilation.md): classifies the missing symbols
# (tools/native/inventory.py → build/native_inventory.tsv, build/native_missing_functions.tsv).
if [ -f build/functions.tsv ] && [ -f ../mac/fragments/00_Rayman_3.pef ]; then
    python3 tools/native/inventory.py "$O/link.log"
    # Globales nouvellement manquantes (une fonction écrite depuis la dernière génération en déclare) : on régénère
    # les définitions natives (tools/native/gen_globals.py --apply) et on reconstruit, une seule fois.
    # EN: Newly missing globals (a function written since the last generation declares some): the native definitions
    # are regenerated (tools/native/gen_globals.py --apply) and the build restarts, only once.
    if [ -n "${R3_REGEN:-}" ] && [ -z "${R3_BUILD_PASS:-}" ] && grep -q '^globale	' build/native_inventory.tsv; then
        echo "missing globals: generating them in src/, then second pass"
        python3 tools/native/gen_globals.py --apply | head -1
        R3_BUILD_PASS=2 exec "$ROOT/tools/native/build.sh" "$O"
    fi
fi
exit 1
