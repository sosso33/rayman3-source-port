#!/bin/sh
# build.sh [SORTIE] : squelette natif. Compile tout src/ pour arm64 (macOS) puis tente l'édition de liens ; classe
# les symboles manquants (tools/native/inventory.py → build/native_inventory.tsv, build/native_missing_functions.tsv).
# Les _Static_assert de taille (dispositions 32 bits figées) sont neutralisés ici seulement : leur liste est écrite
# dans SORTIE/static_sizes.txt.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
O=${1:-${TMPDIR:-/tmp}/r3_native}
CC=${CC:-/opt/homebrew/opt/llvm/bin/clang}
FLAGS="--target=arm64-apple-macos11 -c -O0 -funsigned-char -fno-builtin -w -I $ROOT/src"
rm -rf "$O"; mkdir -p "$O/obj"
for f in "$ROOT"/src/*/*.c; do
    $CC $FLAGS "$f" -fsyntax-only 2>>"$O/sizes.log" >/dev/null
done
grep -o "requirement 'sizeof(struct [A-Za-z_0-9]*) == [0-9]*'" "$O/sizes.log" | sort -u > "$O/static_sizes.txt"
fail=0
for f in "$ROOT"/src/*/*.c; do
    rel=${f#$ROOT/}
    $CC $FLAGS '-D_Static_assert(a,b)=' "$f" -o "$O/obj/$(echo "$rel" | tr / _).o" 2>>"$O/compile.log" || fail=$((fail+1))
done
echo "compilation : $fail échec(s) ; tailles 32 bits figées : $(wc -l < "$O/static_sizes.txt" | tr -d ' ')"
$CC --target=arm64-apple-macos11 "$O"/obj/*.o -o "$O/r3" 2> "$O/link.log" && echo "édition de liens réussie"
python3 "$ROOT/tools/native/inventory.py" "$O/link.log"
