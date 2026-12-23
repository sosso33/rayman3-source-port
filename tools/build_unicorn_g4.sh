#!/bin/sh
# Construit build/unicorn-g4/libunicorn.2.dylib : l'Unicorn de rosetta-ppc (correctifs de fidélité au PPC 7447A :
# FPU, AltiVec, XER…), en bibliothèque partagée pour le module Python. Seule la cible PowerPC 32 bits est liée.
# EN: Builds build/unicorn-g4/libunicorn.2.dylib: the Unicorn of rosetta-ppc (fidelity fixes for the PPC 7447A:
# FPU, AltiVec, XER…), as a shared library for the Python module. Only the 32-bit PowerPC target is linked.
set -e
R3ENV=${R3ENV:-/Volumes/r3env}
U=$R3ENV/rosetta-ppc/build/third_party/unicorn
D="$(cd "$(dirname "$0")/.." && pwd)/build/unicorn-g4"
mkdir -p "$D"
cat > "$D/ppc64_stubs.c" <<'C'
#include <stdlib.h>
int reg_read_ppc64(void *ctx, unsigned int *regs, void **vals, int count) { abort(); }
int reg_write_ppc64(void *ctx, unsigned int *regs, void *const *vals, int count) { abort(); }
void uc_init_ppc64(void *uc) { abort(); }
C
cd "$U"
clang -dynamiclib -o "$D/libunicorn.2.dylib" -Wl,-all_load libunicorn.a libunicorn-common.a libppc-softmmu.a \
    "$D/ppc64_stubs.c" -lpthread -lm 2>&1 | grep -v warning || true
echo "$D/libunicorn.2.dylib"
