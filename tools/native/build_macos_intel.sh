#!/bin/sh
# build_macos_intel.sh [SORTIE] : jeu pour Mac Intel → SORTIE/r3, avec libSDL3.dylib et libMoltenVK.dylib à côté
# (défaut build/macos-intel). Se construit depuis un Mac Apple Silicon ou Intel : tools/native/build.sh avec
# R3_ARCH=x86_64 et les bibliothèques de tools/native/macos_intel_deps.sh (R3_INTEL_DEPS pour un autre dossier).
#   JOBS, R3_OPT, R3_VIDEO… : comme build.sh. Films sautés (R3_VIDEO=null) par défaut ; pour les lire, donner un FFmpeg
#   x86_64 : R3_FFMPEG_PREFIX=/usr/local/opt/ffmpeg (Homebrew Intel). Le jeu dépend alors de ce FFmpeg.
# EN: build_macos_intel.sh [OUTPUT]: game for Intel Macs → OUTPUT/r3, with libSDL3.dylib and libMoltenVK.dylib next to
# it (default build/macos-intel). Builds from an Apple Silicon or Intel Mac: tools/native/build.sh with
# R3_ARCH=x86_64 and the libraries of tools/native/macos_intel_deps.sh (R3_INTEL_DEPS for another folder).
#   JOBS, R3_OPT, R3_VIDEO…: as in build.sh. Movies skipped (R3_VIDEO=null) by default; to play them, give an x86_64
#   FFmpeg: R3_FFMPEG_PREFIX=/usr/local/opt/ffmpeg (Intel Homebrew). The game then depends on that FFmpeg.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
O=${1:-$ROOT/build/macos-intel}
P=${R3_INTEL_DEPS:-$ROOT/build/macos-intel-deps/inst}
[ -f "$P/opt/jpeg-turbo/lib/libjpeg.a" ] || { echo "error: libraries not found in $P (tools/native/macos_intel_deps.sh)"; exit 1; }
command -v "${GLSLC:-glslc}" >/dev/null 2>&1 || { echo "error: glslc not found (./build.sh deps)"; exit 1; }
CC=${CC:-$(brew --prefix 2>/dev/null || echo /opt/homebrew)/opt/llvm/bin/clang}
if [ -z "${R3_VIDEO:-}" ]; then
    if [ -n "${R3_FFMPEG_PREFIX:-}" ]; then R3_VIDEO=ffmpeg; else R3_VIDEO=null; fi
fi
export CC R3_VIDEO
HOMEBREW_PREFIX="$P" VK_PREFIX="$P/opt" R3_ARCH=x86_64 R3_LDFLAGS="-Wl,-rpath,@executable_path" \
    "$ROOT/tools/native/build.sh" "$O"
cp "$P/opt/sdl3/lib/libSDL3.dylib" "$P/opt/vulkan-loader/lib/libMoltenVK.dylib" "$O/"
# Le jeu ne cherche ses bibliothèques qu'à côté de lui (ni le dossier de construction, ni Homebrew).
# EN: The game looks for its libraries only next to itself (neither the build folder nor Homebrew).
install_name_tool -delete_rpath "$P/opt/vulkan-loader/lib" "$O/r3"
echo "to copy: r3, libSDL3.dylib and libMoltenVK.dylib from $O"
