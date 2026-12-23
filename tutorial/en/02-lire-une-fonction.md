# Lesson 2 — Reading a function of the original and its C version

*[Version française](../02-lire-une-fonction.md)*

## Goal

Go from a function of the Mac executable to its C version and back, know what the address comment that precedes it
promises, and show that a readability edit does not change the code the bench compares, whereas an edit to the order of
the computations does change it.

## Read

* `docs/en/decompilation.md`, "Why the Mac PowerPC version rather than Windows": why the reference is the Mac (names
  decorated with the types, structures described field by field, execution function by function).
* `docs/en/decompilation.md`, the rule "Before each function, a comment that starts with the offsets…" and the paragraph
  "Readability".
* `src/mth/mth.c`: the file header and the first four functions. It is the simplest module of the engine (mathematics),
  and the first that was proven.
* `src/platform/r3_base.h`: `R3_FMA`, `R3_FMS`, `R3_CHECK_OFFSET`.

## Run

### The address comment

```
grep -n '^/\* 0x' src/mth/mth.c | head -4
```

```
17:/* 0x82e50 */
23:/* 0x83a70 */
29:/* 0x85cc0 0x4ee0 */
35:/* 0x85d00 : y*y, puis + x*x, puis + z*z (deux fmadds) */
```

Each C function is preceded by a comment that **starts with the offsets of all its copies in the code section** of the
Mac fragment. `MTH_M_xAbs` has two copies (the original compiler, CodeWarrior, duplicated some inline functions):
`0x85cc0` and `0x4ee0`. This comment is not decorative: the bench (`tools/difftest2.py`) and the progress report
(`tools/status.py`) read it to know **which functions of the original to compare with which C function**. A function
without it is never tested.

After the addresses, a sentence says what the function does, and what is there only for fidelity. For the dot product:
`y*y, puis + x*x, puis + z*z (deux fmadds)` (y*y, then + x*x, then + z*z, two fmadds).

### The index of the functions of the original

```
cut -f1-3 build/functions.tsv | grep MTH3D_M_xDotProductVectorORG
```

```
0x085d00	144	MTH3D_M_xDotProductVectorORG__FP17MTH3D_tdstVector_P17MTH3D_tdstVector_
```

Offset, size, **decorated name**. CodeWarrior's decoration carries the types of the parameters: `__F` (function),
`P17MTH3D_tdstVector_` (pointer to a type whose name is 17 characters long), twice. This is where the signatures of the C
come from, and it is what the bench reads to know what to put in which registers. The Windows executable of the same game
has only about 200 names, without types; the Mac one has nearly 6,800.

The address correspondences (`docs/en/decompilation.md`, paragraph "Address mapping", just before the section
"Status"): code section = offset as is; data = offset + `0x2c5350` in the IDA tools; the TOC (register r2) points to
data + `0x8000`. The globals have their register per module: `src/*/globals.tsv`, name, offset in the data section, size,
type and role.

### The original itself

```
python3 tools/disas.py MTH3D_M_xDotProductVectorORG | head -1
python3 tools/disas.py MTH3D_M_xDotProductVectorORG | wc -l
python3 tools/disas.py MTH3D_M_xDotProductVectorORG | grep -c fmadds
```

```
### MTH3D_M_xDotProductVectorORG__FP17MTH3D_tdstVector_P17MTH3D_tdstVector_ @ 0x85d00
      11
2
```

`tools/disas.py MOTIF` disassembles (through llvm-mc, cached in `build/`) the functions of the fragment whose name
contains the pattern, and annotates the loads through the TOC. Here: a header, ten instructions, including **two fused
multiply-adds**. This course does not reproduce the game's assembly; open it on your side, it is short. What you should
see in it: the order. The product Y×Y is done first, then X×X is **added to it in a single operation rounded once**
(`fmadds`), then Z×Z likewise.

This is exactly what the C says:

```c
MTH_tdxReal xDot = p_stA->xY * p_stB->xY;
xDot = R3_FMA(p_stA->xX, p_stB->xX, xDot);
return R3_FMA(p_stA->xZ, p_stB->xZ, xDot);
```

`R3_FMA(a, b, c)` is `__builtin_fmaf`: `a * b + c` with **a single rounding**. The project compiles with
`-ffp-contract=off`: the compiler is not allowed to fuse on its own, so each fusion of the original is written, and no
other appears. This is what makes the result identical **to the bit** on PowerPC, arm64 and x86-64.

### Two words to recognize

```
cat src/*/*.c | grep -c "supposé"
cat src/*/*.c | grep -cw "sic"
```

```
677
318
```

* "**supposé**" (assumed) marks a guessed name or role. The code is exact; the name may be wrong. Real example in
  lesson 4: engine mode 9 is called `MAIN_C_ucEngineModeChangeLevel` in `src/main/main.c` and
  `R3GLUE_C_ucEngineModePlaying` in `port/glue/r3_glue.c`.
* "**sic**" marks a faulty behavior of the original reproduced on purpose. The reference code reproduces the bugs; they
  are listed in `docs/en/bugs_originaux.md`. Do not "fix" them in `src/`: it would be a divergence that the bench would
  report, and the behavior of the game would change.

## Change

Two edits of `MTH3D_M_xDotProductVectorORG`, one after the other. First, take a snapshot of the PowerPC assembly of all
of `src/`, as the bench compiles it. The tool is `tools/native/asmdiff.py`; it stores its snapshots in `build/asmsnap/`,
which is shared: we redirect it to your folder.

```
python3 -c "
import sys; sys.path.insert(0, 'tools/native'); import asmdiff
asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('avant')"
```

```
3695 fonctions, 0 fichier(s) en erreur
```

**Edit 1, readability**: rename the variable `xDot` to `xSum` (three occurrences) and add a comment
`/* Y d'abord, comme l'original */` at the end of the first line.

**Edit 2, computation**: then, swap X and Y in the first two lines (X×X first, then Y×Y fused). Mathematically, it is the
same sum.

## Verify

After edit 1:

```
python3 -c "
import sys; sys.path.insert(0, 'tools/native'); import asmdiff
asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('l02'); sys.exit(asmdiff.diff('avant', 'l02', ['src/mth']))"
```

```
3695 fonctions, 0 fichier(s) en erreur
0 modifiée(s), 0 disparue(s), 0 nouvelle(s)
```

(0 modified, 0 gone, 0 new.) The compiled code has not moved by one instruction: the edit is neutral, for the bench as
for the game.

After edit 2 (snapshot `l02b`):

```
3695 fonctions, 0 fichier(s) en erreur
2 modifiée(s), 0 disparue(s), 0 nouvelle(s)
  MODIFIÉE MTH3D_M_xDotProductVectorORG
  MODIFIÉE MTH_fn_vVectorPlaneProjection
```

Two functions modified, not one: `MTH_fn_vVectorPlaneProjection` calls the dot product, and clang inlined it. A local
edit can change the code of a neighboring function; that is why `asmdiff` compares everything and not only the file
touched. And the bench (lesson 3) confirms that it is no longer the same computation:

```
python3 tools/difftest2.py -n 3000 --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
ÉCHEC MTH3D_M_xDotProductVectorORG @ 0x85d00 : 76/3000 ; cas 27 [('p', 1207962160), ('p', 1207961744)] : f1 : original 34376544256.0 / recompilé 34376548352.0
```

A difference in the last bit of the mantissa: the order of floating-point additions matters.

## Undo

```
git checkout -- src/mth/mth.c
git status --short
```

The repository is back to its earlier state. No native rebuild to do: you compiled nothing for arm64 in this lesson. The
`asmdiff` snapshots stay in `$T/asmsnap`; lesson 5 will use them again.
