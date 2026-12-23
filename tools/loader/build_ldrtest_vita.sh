#!/bin/sh
# Construit le banc du chargeur pour la Vita (ARMv7) : build/ldrtest_vita/ldrtest.vpk (titre R3LD00001), avec vitasdk.
# Tables : port/loader/r3_loader_tables_armv7.c (python3 tools/loader/gen_loader.py --cible=armv7).
# Exécution dans Vita3K : tools/loader/vita3k_ldrtest.sh ; sur la console : installer le .vpk, écrire
# ux0:data/r3/ldrtest.txt (une invocation par ligne, comme la ligne de commande de ldrtest) et lancer.
# EN: Builds the loader test bench for the Vita (ARMv7): build/ldrtest_vita/ldrtest.vpk (title R3LD00001), with
# vitasdk. Tables: port/loader/r3_loader_tables_armv7.c (python3 tools/loader/gen_loader.py --cible=armv7).
# Running in Vita3K: tools/loader/vita3k_ldrtest.sh; on the console: install the .vpk, write
# ux0:data/r3/ldrtest.txt (one invocation per line, like the ldrtest command line) and launch.
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
VITASDK=${VITASDK:-$HOME/vitasdk}
PATH="$VITASDK/bin:$PATH"
OUT=${OUT:-$R/build/ldrtest_vita}
TITLE=R3LD00001
mkdir -p "$OUT"
arm-vita-eabi-gcc -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wl,-q \
    -I"$R/port/loader" -o "$OUT/ldrtest.elf" "$R/tools/loader/ldrtest.c" "$R/port/loader/r3_loader.c" \
    "$R/port/loader/r3_loader_rules.c" "$R/port/loader/r3_loader_tables_armv7.c" -lSceLibKernel_stub
vita-elf-create "$OUT/ldrtest.elf" "$OUT/ldrtest.velf" >/dev/null
vita-make-fself -s "$OUT/ldrtest.velf" "$OUT/eboot.bin" >/dev/null
vita-mksfoex -s TITLE_ID=$TITLE "R3 ldrtest" "$OUT/param.sfo"
vita-pack-vpk -s "$OUT/param.sfo" -b "$OUT/eboot.bin" "$OUT/ldrtest.vpk" >/dev/null
echo "$OUT/ldrtest.vpk ($TITLE)"
