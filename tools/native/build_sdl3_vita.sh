#!/bin/sh
# build_sdl3_vita.sh [PRÉFIXE] : la SDL3 pour la PS Vita (le vitasdk n'en fournit que la SDL2), statique, réduite au
# son (pilote vita : sceAudioOut). Sert au dorsal de son sdl3, commun au Mac et à la Vita. Sources : publication
# officielle libsdl-org, version R3_SDL3_VERSION. Résultat : PRÉFIXE/lib/libSDL3.a, PRÉFIXE/include/SDL3.
# Rien n'est installé dans le vitasdk.
# EN: build_sdl3_vita.sh [PREFIX]: SDL3 for the PS Vita (vitasdk only provides SDL2), static, reduced to sound
# (vita driver: sceAudioOut). Used by the sdl3 sound backend, common to Mac and Vita. Sources: official
# libsdl-org release, version R3_SDL3_VERSION. Result: PREFIX/lib/libSDL3.a, PREFIX/include/SDL3.
# Nothing is installed in vitasdk.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
P=${1:-$ROOT/build/vita-deps/sdl3}
V=${R3_SDL3_VERSION:-3.4.18}
VITASDK=${VITASDK:-$HOME/vitasdk}
PATH="$VITASDK/bin:$PATH"
W=$(dirname "$P")/sdl3-work
mkdir -p "$W"
if [ ! -f "$W/src-$V/CMakeLists.txt" ]; then
    curl -fsSL -o "$W/SDL3-$V.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$V/SDL3-$V.tar.gz"
    rm -rf "$W/src-$V"; mkdir -p "$W/src-$V"
    tar xzf "$W/SDL3-$V.tar.gz" -C "$W/src-$V" --strip-components=1
fi
rm -rf "$W/build"
cmake -S "$W/src-$V" -B "$W/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$P" -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=OFF \
    -DSDL_TEST_LIBRARY=OFF -DSDL_EXAMPLES=OFF -DSDL_AUDIO=ON -DSDL_VIDEO=OFF -DSDL_RENDER=OFF -DSDL_GPU=OFF \
    -DSDL_JOYSTICK=OFF -DSDL_HAPTIC=OFF -DSDL_SENSOR=OFF -DSDL_CAMERA=OFF -DSDL_HIDAPI=OFF -DSDL_POWER=OFF \
    -DSDL_DIALOG=OFF -DSDL_TRAY=OFF > "$W/cmake.log" 2>&1 || { echo "SDL3 : configuration en échec ($W/cmake.log)"; exit 1; }
cmake --build "$W/build" > "$W/build.log" 2>&1 || { echo "SDL3 : compilation en échec ($W/build.log)"; exit 1; }
rm -rf "$P"; cmake --install "$W/build" > /dev/null
echo "SDL3 $V pour la Vita : $P/lib/libSDL3.a"
