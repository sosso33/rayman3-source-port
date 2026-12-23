#!/bin/sh
# Compilation de rayman3-source-port ; ./build.sh help.
# EN: Builds rayman3-source-port; ./build.sh help.
set -eu
cd "$(dirname "$0")"
VITASDK=${VITASDK:-$HOME/vitasdk}
FORMULAE="llvm sdl3 jpeg-turbo libpng vulkan-headers vulkan-loader molten-vk shaderc ffmpeg"

usage() {
    cat <<'U'
usage: ./build.sh [COMMAND]
  macos          build the macOS game -> build/macos/r3 (default on a Mac)
  macos-intel    build the game for Intel Macs (experimental) -> build/macos-intel/r3 (needs cmake, ninja)
  vita           build the PS Vita package -> build/vita/rayman3.vpk (needs vitasdk)
  windows        cross-build the Windows x64 game with mingw-w64 -> build/windows/r3.exe (needs mingw-w64, cmake, ninja)
  deps           check the macOS dependencies; "deps --install" installs the missing ones with Homebrew
  clean          delete build/macos (settings and saves are elsewhere, nothing else is touched)
  help           this text
Then: ./run.sh PATH_TO_GAME_DATA. Build options (JOBS, R3_OPT, backends): header of tools/native/build.sh.
U
}

missing() {
    prefix=${HOMEBREW_PREFIX:-$(brew --prefix)}
    for f in $FORMULAE; do [ -d "$prefix/opt/$f" ] || printf '%s ' "$f"; done
}

deps() {
    command -v brew >/dev/null || { echo "Homebrew is required: https://brew.sh"; exit 1; }
    m=$(missing)
    if [ -z "$m" ]; then echo "dependencies: all present"; return 0; fi
    if [ "${1:-}" = --install ]; then
        # shellcheck disable=SC2086
        brew install $m
    else
        echo "missing: $m"; echo "install them with: ./build.sh deps --install"; return 1
    fi
}

case "${1:-macos}" in
    macos)
        [ "$(uname -s)" = Darwin ] || { echo "The desktop build only supports macOS for now (see README, Platforms)."; exit 1; }
        deps
        exec tools/native/build.sh "$PWD/build/macos" ;;
    macos-intel)
        [ "$(uname -s)" = Darwin ] || { echo "The macOS builds need a Mac."; exit 1; }
        [ -f "${R3_INTEL_DEPS:-build/macos-intel-deps/inst}/opt/jpeg-turbo/lib/libjpeg.a" ] || tools/native/macos_intel_deps.sh
        exec tools/native/build_macos_intel.sh "$PWD/build/macos-intel" ;;
    vita)
        [ -x "$VITASDK/bin/arm-vita-eabi-gcc" ] || { echo "vitasdk not found in $VITASDK (set VITASDK; https://vitasdk.org)"; exit 1; }
        exec tools/native/build_vita.sh "$PWD/build/vita" ;;
    windows)
        [ -f "${R3_WIN_DEPS:-build/windows-deps/inst}/lib/libjpeg.a" ] || tools/native/windows_deps.sh
        exec tools/native/build_windows.sh "$PWD/build/windows" ;;
    deps) shift; deps "$@" ;;
    clean) rm -rf build/macos; echo "build/macos deleted" ;;
    help|-h|--help) usage ;;
    *) usage; exit 2 ;;
esac
