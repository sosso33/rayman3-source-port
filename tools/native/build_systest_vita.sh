#!/bin/sh
# Construit le banc de la couche système pour la Vita : build/systest_vita/systest.vpk (titre R3ST00001), avec
# vitasdk. Exécution dans Vita3K : tools/native/vita3k_systest.sh ; sur la console : installer le .vpk et lancer,
# le journal est ux0:data/r3/systest.log.
# EN: Builds the test bench of the system layer for the Vita: build/systest_vita/systest.vpk (title R3ST00001),
# with vitasdk. Running in Vita3K: tools/native/vita3k_systest.sh; on the console: install the .vpk and launch,
# the log is ux0:data/r3/systest.log.
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
VITASDK=${VITASDK:-$HOME/vitasdk}
PATH="$VITASDK/bin:$PATH"
OUT=${OUT:-$R/build/systest_vita}
TITLE=R3ST00001
mkdir -p "$OUT"
arm-vita-eabi-gcc -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wl,-q -I"$R/port" -o "$OUT/systest.elf" \
    "$R/tools/native/systest.c" "$R/port/sys/vita/r3_sys_vita.c" -lSceRtc_stub -lSceLibKernel_stub
vita-elf-create "$OUT/systest.elf" "$OUT/systest.velf" >/dev/null
vita-make-fself -s "$OUT/systest.velf" "$OUT/eboot.bin" >/dev/null
vita-mksfoex -s TITLE_ID=$TITLE "R3 systest" "$OUT/param.sfo"
vita-pack-vpk -s "$OUT/param.sfo" -b "$OUT/eboot.bin" "$OUT/systest.vpk" >/dev/null
echo "$OUT/systest.vpk ($TITLE)"
