#!/bin/sh
# windows_deps.sh [DOSSIER] : bibliothèques de la construction Windows (défaut build/windows-deps) → DOSSIER/inst.
# Télécharge les archives officielles (sommes vérifiées) : SDL3 déjà compilé, zlib, libpng et libjpeg-turbo compilés ici.
# Demande mingw-w64, cmake, ninja et curl.
# EN: windows_deps.sh [FOLDER]: libraries of the Windows build (default build/windows-deps) → FOLDER/inst.
# Downloads the official archives (checksums verified): prebuilt SDL3; zlib, libpng and libjpeg-turbo are built here.
# Needs mingw-w64, cmake, ninja and curl.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
D=${1:-$ROOT/build/windows-deps}
H=${R3_WIN_HOST:-x86_64-w64-mingw32}
JOBS=${JOBS:-4}
for t in "$H-gcc" "$H-windres" cmake ninja curl; do
    command -v "$t" >/dev/null 2>&1 || { echo "error: $t not found (Homebrew: brew install mingw-w64 cmake ninja)"; exit 1; }
done
mkdir -p "$D/dl" "$D/inst"
D=$(cd "$D" && pwd)
cd "$D/dl"
get() {   # fichier, somme SHA-256, adresse | EN: file, SHA-256 checksum, URL
    [ -f "$1" ] || { echo "download: $1"; curl -fsSL -o "$1.part" "$3" && mv "$1.part" "$1"; }
    [ "$(openssl dgst -sha256 "$1" | sed 's/.*= *//')" = "$2" ] || { echo "error: wrong checksum: $D/dl/$1"; exit 1; }
    tar xzf "$1"
}
G=https://github.com
get SDL3-devel-3.4.18-mingw.tar.gz 049b9dd711e3fb3f8d84feb998dfec54a75e17cf539c4a80ff4d058d839771cf \
    $G/libsdl-org/SDL/releases/download/release-3.4.18/SDL3-devel-3.4.18-mingw.tar.gz
get zlib-1.3.1.tar.gz 9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23 \
    $G/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz
get libpng-1.6.59.tar.gz 2540302a1844ad2b2b501977abecfa850f265f97b78f065a712ab4074a89f5b5 \
    $G/pnggroup/libpng/archive/refs/tags/v1.6.59.tar.gz
get libjpeg-turbo-3.2.0.tar.gz 6f30092cef9fb839779646608f4ee14ae3cbac989c47fa05e841b0841f09878e \
    $G/libjpeg-turbo/libjpeg-turbo/releases/download/3.2.0/libjpeg-turbo-3.2.0.tar.gz
cp -R SDL3-3.4.18/x86_64-w64-mingw32/include SDL3-3.4.18/x86_64-w64-mingw32/lib SDL3-3.4.18/x86_64-w64-mingw32/bin "$D/inst/"
cd "$D"
lib() {   # nom, dossier des sources, options | EN: name, source folder, options
    n=$1 s=$2; shift 2
    echo "build: $n"
    { cmake -G Ninja -S "dl/$s" -B "b-$n" -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=AMD64 \
        -DCMAKE_C_COMPILER="$H-gcc" -DCMAKE_RC_COMPILER="$H-windres" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$D/inst" -DCMAKE_FIND_ROOT_PATH="$D/inst" \
        -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY "$@" &&
        ninja -j "$JOBS" -C "b-$n" install; } > "$n.log" 2>&1 || { echo "error: $D/$n.log"; tail -20 "$n.log"; exit 1; }
}
echo "build: zlib"
make -C dl/zlib-1.3.1 -f win32/Makefile.gcc PREFIX="$H-" libz.a > zlib.log 2>&1 || { echo "error: $D/zlib.log"; exit 1; }
cp dl/zlib-1.3.1/libz.a inst/lib/; cp dl/zlib-1.3.1/zlib.h dl/zlib-1.3.1/zconf.h inst/include/
lib png libpng-1.6.59 -DPNG_SHARED=OFF -DPNG_TESTS=OFF -DPNG_TOOLS=OFF \
    -DZLIB_INCLUDE_DIR="$D/inst/include" -DZLIB_LIBRARY="$D/inst/lib/libz.a"
lib jpeg libjpeg-turbo-3.2.0 -DENABLE_SHARED=OFF -DWITH_SIMD=OFF -DWITH_TURBOJPEG=OFF
echo "libraries: $D/inst"
