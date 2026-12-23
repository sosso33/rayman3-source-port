#!/bin/sh
# Construit et lance le banc de rendu (tools/native/rentest.c) sur macOS avec le dorsal Vulkan, hors écran :
# build/rentest/rentest.png (image de référence du dorsal GXM). Nuanceurs : port/render/vulkan/build.sh.
# EN: Builds and runs the render test bench (tools/native/rentest.c) on macOS with the Vulkan backend, offscreen:
# build/rentest/rentest.png (reference image of the GXM backend). Shaders: port/render/vulkan/build.sh.
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
O=$ROOT/build/rentest
CC=${CC:-/opt/homebrew/opt/llvm/bin/clang}
fail=0
mkdir -p "$O"
. "$ROOT/port/render/vulkan/build.sh"
[ "$fail" = 0 ] || { echo "nuanceurs : échec ($O/compile.log)"; exit 1; }
$CC -O2 -Wall -Wextra -I "$ROOT/port" $RENDER_CFLAGS -I/opt/homebrew/opt/libpng/include -o "$O/rentest" \
    "$ROOT/tools/native/rentest.c" "$ROOT/tools/native/rentest_stubs.c" "$ROOT/port/render/vulkan/r3_render_vulkan.c" \
    "$ROOT/port/render/common/r3_png.c" "$ROOT/port/r3_prof.c" "$ROOT/port/sys/posix/r3_sys_posix.c" \
    /opt/homebrew/opt/libpng/lib/libpng16.a -lz $RENDER_LIBS
cd "$ROOT" && "$O/rentest"
