#!/bin/sh
# Construit le banc de rendu pour la Vita avec le dorsal GXM : build/rentest_vita/rentest.vpk (titre R3RT00001).
# Exécution : tools/native/vita3k_rentest.sh, ou installer le .vpk sur la console ; image ux0:data/r3/rentest.png
# à comparer à build/rentest/rentest.png (tools/native/build_rentest.sh, macOS). Il faut ur0:data/libshacccg.suprx.
# EN: Builds the render test bench for the Vita with the GXM backend: build/rentest_vita/rentest.vpk (title
# R3RT00001). Running: tools/native/vita3k_rentest.sh, or install the .vpk on the console; image
# ux0:data/r3/rentest.png to compare with build/rentest/rentest.png (tools/native/build_rentest.sh, macOS).
# ur0:data/libshacccg.suprx is required.
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
VITASDK=${VITASDK:-$HOME/vitasdk}
PATH="$VITASDK/bin:$PATH"
OUT=${OUT:-$R/build/rentest_vita}
TITLE=R3RT00001
mkdir -p "$OUT"
arm-vita-eabi-gcc -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wl,-q -I"$R/port" -o "$OUT/rentest.elf" \
    "$R/tools/native/rentest.c" "$R/tools/native/rentest_stubs.c" "$R/port/render/gxm/r3_render_gxm.c" \
    "$R/port/render/gxm/r3_gxm_shaders.c" "$R/port/render/common/r3_png.c" "$R/port/r3_prof.c" \
    "$R/port/sys/vita/r3_sys_vita.c" \
    -lpng -lz -lm -lSceGxm_stub -lSceDisplay_stub -lSceShaccCg_stub_weak -lSceRtc_stub -lSceLibKernel_stub
vita-elf-create "$OUT/rentest.elf" "$OUT/rentest.velf" >/dev/null
vita-make-fself -s "$OUT/rentest.velf" "$OUT/eboot.bin" >/dev/null
vita-mksfoex -s TITLE_ID=$TITLE "R3 rentest" "$OUT/param.sfo"
vita-pack-vpk -s "$OUT/param.sfo" -b "$OUT/eboot.bin" "$OUT/rentest.vpk" >/dev/null
echo "$OUT/rentest.vpk ($TITLE)"
