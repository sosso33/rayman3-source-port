#!/bin/sh
# Construit le banc du chargeur natif (tools/loader/ldrtest.c + port/loader) ; ASAN=0 : sans AddressSanitizer.
# Tables régénérées si le schéma ou les dispositions ont changé : python3 tools/loader/gen_loader.py
# EN: Builds the test bench of the native loader (tools/loader/ldrtest.c + port/loader); ASAN=0: without
# AddressSanitizer. Tables regenerated if the schema or layouts have changed: python3 tools/loader/gen_loader.py
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${OUT:-$R/build/ldrtest}
CIBLE=${CIBLE:-$(uname -m | sed 's/aarch64/arm64/')}
FL="-O2 -g -std=c11 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function"
[ "${ASAN:-1}" = 1 ] && FL="$FL -fsanitize=address,undefined -fno-omit-frame-pointer"
cc $FL -I"$R/port/loader" -o "$OUT" "$R/tools/loader/ldrtest.c" "$R/port/loader/r3_loader.c" \
   "$R/port/loader/r3_loader_rules.c" "$R/port/loader/r3_loader_tables_$CIBLE.c"
echo "$OUT"
