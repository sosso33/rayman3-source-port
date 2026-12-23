#!/bin/sh
# macos_intel_deps.sh [DOSSIER] : bibliothèques de la construction pour Mac Intel (défaut build/macos-intel-deps) →
# DOSSIER/inst, rangé comme un préfixe Homebrew (opt/<nom>/) pour tools/native/build.sh. Télécharge les archives
# officielles (sommes vérifiées) : SDL3 et MoltenVK déjà compilés (universels), libpng et libjpeg-turbo compilés ici.
# Demande cmake, ninja et curl.
# EN: macos_intel_deps.sh [FOLDER]: libraries of the Intel Mac build (default build/macos-intel-deps) → FOLDER/inst,
# laid out like a Homebrew prefix (opt/<name>/) for tools/native/build.sh. Downloads the official archives (checksums
# verified): prebuilt SDL3 and MoltenVK (universal); libpng and libjpeg-turbo are built here. Needs cmake, ninja and
# curl.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
D=${1:-$ROOT/build/macos-intel-deps}
JOBS=${JOBS:-4}
for t in cmake ninja curl; do
    command -v "$t" >/dev/null 2>&1 || { echo "error: $t not found (Homebrew: brew install cmake ninja)"; exit 1; }
done
mkdir -p "$D/dl" "$D/inst/opt"
D=$(cd "$D" && pwd)
OPT="$D/inst/opt"
cd "$D/dl"
get() {   # fichier, somme SHA-256, adresse | EN: file, SHA-256 checksum, URL
    [ -f "$1" ] || { echo "download: $1"; curl -fsSL -o "$1.part" "$3" && mv "$1.part" "$1"; }
    [ "$(openssl dgst -sha256 "$1" | sed 's/.*= *//')" = "$2" ] || { echo "error: wrong checksum: $D/dl/$1"; exit 1; }
}
G=https://github.com
get SDL3-3.4.18.dmg c1adf3da91108dbc3e4205da5dacebc203085d283fa89e86eb2c889abd03a853 \
    $G/libsdl-org/SDL/releases/download/release-3.4.18/SDL3-3.4.18.dmg
get MoltenVK-1.4.2-macos.tar f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e \
    $G/KhronosGroup/MoltenVK/releases/download/v1.4.2/MoltenVK-macos.tar
get libpng-1.6.59.tar.gz 2540302a1844ad2b2b501977abecfa850f265f97b78f065a712ab4074a89f5b5 \
    $G/pnggroup/libpng/archive/refs/tags/v1.6.59.tar.gz
get libjpeg-turbo-3.2.0.tar.gz 6f30092cef9fb839779646608f4ee14ae3cbac989c47fa05e841b0841f09878e \
    $G/libjpeg-turbo/libjpeg-turbo/releases/download/3.2.0/libjpeg-turbo-3.2.0.tar.gz
for a in MoltenVK-1.4.2-macos.tar libpng-1.6.59.tar.gz libjpeg-turbo-3.2.0.tar.gz; do tar xf "$a"; done

# SDL3 : la bibliothèque du framework, seule et renommée (posée à côté de r3, sans la structure du framework)
# EN: SDL3: the framework's library, alone and renamed (placed next to r3, without the framework structure)
mkdir -p "$OPT/sdl3/lib" "$OPT/sdl3/include/SDL3" "$OPT/vulkan-loader/lib" "$OPT/vulkan-headers"
# point de montage dans le dossier temporaire : un disque exFAT n'en accepte pas
# EN: mount point in the temporary folder: an exFAT disk does not accept one
MNT=$(mktemp -d "${TMPDIR:-/tmp}/r3sdl.XXXXXX")
hdiutil attach SDL3-3.4.18.dmg -nobrowse -readonly -mountpoint "$MNT" >/dev/null 2>&1 ||
    { echo "error: cannot open $D/dl/SDL3-3.4.18.dmg"; exit 1; }
F="$MNT/SDL3.xcframework/macos-arm64_x86_64/SDL3.framework"
ok=1
cp "$F/Versions/A/SDL3" "$OPT/sdl3/lib/libSDL3.dylib" && cp "$F"/Versions/A/Headers/*.h "$OPT/sdl3/include/SDL3/" || ok=0
hdiutil detach "$MNT" >/dev/null 2>&1 && rmdir "$MNT" || echo "warning: $MNT is still mounted"
[ "$ok" = 1 ] || { echo "error: SDL3 not found in the disk image"; exit 1; }
chmod u+w "$OPT/sdl3/lib/libSDL3.dylib"
install_name_tool -id @rpath/libSDL3.dylib "$OPT/sdl3/lib/libSDL3.dylib" 2>/dev/null
codesign -f -s - "$OPT/sdl3/lib/libSDL3.dylib" 2>/dev/null

# MoltenVK sert directement de bibliothèque Vulkan : ni chargeur ni fichier ICD à installer sur le Mac cible.
# EN: MoltenVK is used directly as the Vulkan library: no loader or ICD file to install on the target Mac.
M=MoltenVK/MoltenVK
cp "$M/dynamic/dylib/macOS/libMoltenVK.dylib" "$OPT/vulkan-loader/lib/libMoltenVK.dylib"
cp "$OPT/vulkan-loader/lib/libMoltenVK.dylib" "$OPT/vulkan-loader/lib/libvulkan.dylib"
cp -R "$M/include" "$OPT/vulkan-headers/"

cd "$D"
lib() {   # nom Homebrew, dossier des sources, options | EN: Homebrew name, source folder, options
    n=$1 s=$2; shift 2
    echo "build: $n"
    { cmake -G Ninja -S "dl/$s" -B "b-$n" -DCMAKE_OSX_ARCHITECTURES=x86_64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$OPT/$n" -DCMAKE_INSTALL_LIBDIR=lib "$@" &&
        ninja -j "$JOBS" -C "b-$n" install; } > "$n.log" 2>&1 || { echo "error: $D/$n.log"; tail -20 "$n.log"; exit 1; }
}
lib libpng libpng-1.6.59 -DPNG_SHARED=OFF -DPNG_FRAMEWORK=OFF -DPNG_TESTS=OFF -DPNG_TOOLS=OFF -DPNG_HARDWARE_OPTIMIZATIONS=OFF
lib jpeg-turbo libjpeg-turbo-3.2.0 -DENABLE_SHARED=OFF -DWITH_SIMD=OFF -DWITH_TURBOJPEG=OFF
echo "libraries: $D/inst"
