#!/bin/sh
# build_windows.sh [SORTIE] : jeu pour Windows x64, compilé depuis macOS ou Linux avec mingw-w64 → SORTIE/r3.exe.
# Entrée simple : ./build.sh windows. Bibliothèques : tools/native/windows_deps.sh (R3_WIN_DEPS, défaut build/windows-deps/inst).
#   JOBS=N, R3_OPT=-O0, R3_RENDER, R3_SOUND, R3_VIDEO : comme build.sh. Films sautés (R3_VIDEO=null) par défaut ;
#   R3_VIDEO=ffmpeg demande un FFmpeg pour Windows (R3_FFMPEG_PREFIX : include/, lib/).
# EN: build_windows.sh [OUTPUT]: game for Windows x64, cross-compiled from macOS or Linux with mingw-w64 → OUTPUT/r3.exe.
# Simple entry: ./build.sh windows. Libraries: tools/native/windows_deps.sh (R3_WIN_DEPS, default build/windows-deps/inst).
#   JOBS=N, R3_OPT=-O0, R3_RENDER, R3_SOUND, R3_VIDEO: as in build.sh. Movies skipped (R3_VIDEO=null) by default;
#   R3_VIDEO=ffmpeg needs a Windows FFmpeg (R3_FFMPEG_PREFIX: include/, lib/).
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
O=${1:-${TMPDIR:-/tmp}/r3_windows}
mkdir -p "$O/obj" || exit 1
O=$(cd "$O" && pwd)
case "$ROOT$O" in *' '*) echo "error: the repository and output paths must not contain spaces ($ROOT, $O)"; exit 1 ;; esac
cd "$ROOT" || exit 1
H=${R3_WIN_HOST:-x86_64-w64-mingw32}
D=${R3_WIN_DEPS:-$ROOT/build/windows-deps/inst}
command -v "$H-gcc" >/dev/null 2>&1 || { echo "error: $H-gcc not found (Homebrew: brew install mingw-w64)"; exit 1; }
[ -f "$D/include/SDL3/SDL.h" ] || { echo "error: Windows libraries not found in $D (tools/native/windows_deps.sh)"; exit 1; }
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}
R3_RENDER=${R3_RENDER:-vulkan} R3_SOUND=${R3_SOUND:-sdl3} R3_VIDEO=${R3_VIDEO:-null}
# Garde-fous de build.sh, et ceux de GCC ; -mfma : les FMA de l'original sont explicites (processeurs depuis 2013).
# EN: Safeguards of build.sh, plus GCC's; -mfma: the original's FMAs are explicit (processors since 2013).
SAFE="-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -ffp-contract=off -fno-aggressive-loop-optimizations -mfma"
OPT=${R3_OPT:--O2}
find "$O/obj" -name '*.o' -delete; rm -f "$O/r3.exe"
: > "$O/compile.log"
RENDER_CFLAGS=""; RENDER_LIBS=""; VIDEO_CFLAGS=""; VIDEO_LIBS=""; fail=0
if [ "$R3_RENDER" = vulkan ]; then
    # en-têtes de Vulkan et glslc de la machine ; seuls les en-têtes communs sont utilisés
    # EN: the machine's Vulkan headers and glslc; only the common headers are used
    VK_PREFIX=${VK_PREFIX:-${HOMEBREW_PREFIX:-$(brew --prefix 2>/dev/null || echo /usr)}/opt}
    . port/render/vulkan/build.sh
    [ "$fail" = 0 ] || { echo "shaders: $fail failure(s)"; tail -20 "$O/compile.log"; exit 1; }
fi
if [ "$R3_VIDEO" = ffmpeg ]; then
    : "${R3_FFMPEG_PREFIX:?R3_VIDEO=ffmpeg needs R3_FFMPEG_PREFIX (FFmpeg for Windows)}"
    VIDEO_CFLAGS="-I$R3_FFMPEG_PREFIX/include"
    VIDEO_LIBS="-L$R3_FFMPEG_PREFIX/lib -lavformat -lavcodec -lswscale -lswresample -lavutil"
fi
GAME_FLAGS="-c $OPT $SAFE -DR3_NATIVE -funsigned-char -fno-builtin -w -I src -I$D/include"
PORT_FLAGS="-c $OPT $SAFE -std=gnu17 -D__USE_MINGW_ANSI_STDIO=1 -Wall -Wextra -Wno-format-truncation -I port -I$D/include $RENDER_CFLAGS $VIDEO_CFLAGS"
LOADER_FLAGS="-c -O2 -Wall -Wextra -Wno-unterminated-string-initialization -I port/loader"
{
    for f in src/*/*.c port/glue/*.c; do echo "game $f"; done
    for f in port/*.c port/sys/win32/*.c port/host/sdl3/*.c port/render/common/*.c port/render/"$R3_RENDER"/*.c \
             port/sound/"$R3_SOUND"/*.c port/video/common/*.c port/video/"$R3_VIDEO"/*.c; do
        [ -f "$f" ] && echo "port $f"
    done
    for f in r3_loader r3_loader_rules r3_loader_tables_x86_64; do echo "loader port/loader/$f.c"; done
} > "$O/files.txt"
export H GAME_FLAGS PORT_FLAGS LOADER_FLAGS O
# shellcheck disable=SC2016
xargs -P "$JOBS" -n 2 sh -c '
    o="$O/obj/$(echo "$1" | tr / _).o"
    case "$0" in
        game)   $H-gcc $GAME_FLAGS "-D_Static_assert(a,b)=" "$1" -o "$o" ;;
        port)   $H-gcc $PORT_FLAGS "$1" -o "$o" ;;
        loader) $H-gcc $LOADER_FLAGS "$1" -o "$o" ;;
    esac > "$o.log" 2>&1 || echo "$1"
' < "$O/files.txt" > "$O/failures.txt"
cat "$O"/obj/*.log >> "$O/compile.log"; rm -f "$O"/obj/*.log
echo "compiled $(wc -l < "$O/files.txt" | tr -d ' ') files, $(wc -l < "$O/failures.txt" | tr -d ' ') failure(s)"
[ -s "$O/failures.txt" ] && { cat "$O/failures.txt"; echo "details: $O/compile.log"; exit 1; }

# Le jeu et port/ définissent des fonctions aux noms de Win32 et de la bibliothèque de Microsoft (CreateWindowExA, Sleep,
# rand…) : renommées r3w_* dans tous les objets sauf le dorsal système, seul à appeler les vraies. La liste est
# calculée : nos symboles que les bibliothèques du système définissent aussi.
# EN: The game and port/ define functions with the names of Win32 and of Microsoft's C library (CreateWindowExA, Sleep,
# rand…): renamed to r3w_* in every object except the system backend, the only one calling the real ones. The list is
# computed: our symbols that the system libraries define too.
SYSLIBS="kernel32 user32 gdi32 advapi32 shell32 winmm ole32 dinput8 psapi msvcrt ucrt ucrtbase mingwex"
for l in $SYSLIBS; do
    f=$($H-gcc -print-file-name="lib$l.a"); [ -f "$f" ] && $H-nm -g --defined-only "$f" 2>/dev/null
done | awk 'NF == 3 {sub(/^__imp_/, "", $3); print $3}' | sort -u > "$O/system_symbols.txt"
find "$O/obj" -name '*.o' ! -name 'port_sys_win32_*' > "$O/objects.txt"
xargs $H-nm -g --defined-only < "$O/objects.txt" 2>/dev/null | awk 'NF == 3 {print $3}' | sort -u |
    comm -12 - "$O/system_symbols.txt" | awk '{print $1, "r3w_" $1}' > "$O/renames.txt"
xargs -P "$JOBS" -n 1 $H-objcopy --redefine-syms="$O/renames.txt" < "$O/objects.txt" || exit 1

# Bibliothèque d'importation de vulkan-1.dll (livrée avec le pilote), réduite aux fonctions appelées
# EN: Import library of vulkan-1.dll (shipped with the driver), limited to the functions called
if [ "$R3_RENDER" = vulkan ]; then
    { echo "LIBRARY vulkan-1.dll"; echo EXPORTS
      $H-nm -u "$O"/obj/port_render_vulkan_*.o | awk '$2 ~ /^vk[A-Z]/ {print "  " $2}' | sort -u; } > "$O/vulkan-1.def"
    $H-dlltool -d "$O/vulkan-1.def" -l "$O/libvulkan-1.a" || exit 1
    RENDER_LIBS="$O/libvulkan-1.a"
fi
$H-windres -I port/sys/win32 port/sys/win32/r3.rc -o "$O/obj/r3_rc.o" || exit 1
ALIASES=$(awk '!/^#/ && NF >= 2 {printf " -Wl,--defsym,%s=%s", $1, $2}' tools/native/aliases.txt)
# Pile de 8 Mo comme sous macOS ; console gardée pour les messages
# EN: 8 MB stack as on macOS; console kept for the messages
# shellcheck disable=SC2086
if $H-gcc "$O"/obj/*.o $ALIASES -static -L"$D/lib" -lpng16 -ljpeg -lz "$D/lib/libSDL3.dll.a" $RENDER_LIBS $VIDEO_LIBS -lshell32 -lpsapi \
        -Wl,--stack,8388608 -o "$O/r3.exe" 2> "$O/link.log"; then
    cp "$D/bin/SDL3.dll" "$O/" || exit 1
    echo "linked: $O/r3.exe (Windows x64; render $R3_RENDER, sound $R3_SOUND, video $R3_VIDEO)"
    exit 0
fi
echo "link failed: $O/link.log"; grep -E 'undefined|multiple' "$O/link.log" | sed 's/.*: //' | sort -u | head -20
exit 1
