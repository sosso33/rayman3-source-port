# Lesson 3 — Proving a function at the bench

*[Version française](../03-prouver-au-banc.md)*

## Goal

Put a function through the differential test bench (`tools/difftest2.py`), know what it compares and with what, break a
floating-point fusion, and see with your own eyes that a bench at 50 cases can see nothing.

## Read

* `docs/en/decompilation.md`, "Benches": the first paragraph (how the bench compiles, loads and draws its inputs), then the
  entries "cache" and "number of cases". The rest (speed, safeguards) as needed.
* `docs/en/decompilation.md`, "Compilation rules": why `-ffp-contract=off`, `-fwrapv`, `-fno-strict-aliasing`.
* `tools/difftest2.py`, the function `main`: the options, the loop over `dt.discover()` (this is where the address
  comments of lesson 2 are read), the final line.

## What the bench does

`difftest2.py`:

1. compiles all of `src/` (or the modules given by `--src`) for **32-bit PowerPC** with clang
   (`--target=powerpc-unknown-linux-gnu -mcpu=7450`), without `R3_NATIVE`;
2. loads this image **and** the original fragment (`../mac/fragments/00_Rayman_3.pef`) into the same emulator, a Unicorn
   corrected to behave like the G4 (`build/unicorn-g4/`);
3. for each original copy found through the address comments, draws inputs at random (a 4 KB test zone, pointers into it,
   small integers, floats with their edge cases, the globals the function reads), executes the original, then the C
   version, on the same memory;
4. compares **to the bit** the memory written, the globals, the integer result (r3) and the floating-point result (f1).

A draw where the original itself faults (a pointer drawn at random that it dereferences) does not count: it is an invalid
input. `-n` sets the number of **fault-free** cases to obtain.

When the C calls a function not yet written, a hook calls the original's: both versions execute the same called code. The
final line lists them ("raccords vers l'original", hooks to the original).

## Run

Always with the three options that keep the bench in your folder:

* `--build $T/ppc`: the PowerPC build (otherwise `build/ppc`, shared);
* `--json $T/dt.json`: the results (otherwise `build/difftest.json`, which `tools/status.py` reads for everyone);
* `--no-cache`: neither reads nor writes the shared cache `build/bench_cache/`. Without it, a function whose fingerprint
  (its assembly, that of what it calls, the version of the bench) has not changed is taken from the cache, marked
  `[cache]`, without being replayed: that is what you want day to day, not for learning.

```
python3 tools/difftest2.py --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
OK    MTH3D_M_xDotProductVectorORG @ 0x85d00 (50 cas sans faute sur 52 tirés, 0 globales)
1 fonction(s) d'origine identique(s), 0 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 2 s (1 testée(s), 0 du cache)
```

To read: `OK`, the address of the copy tested, `50 cas sans faute sur 52 tirés` (50 fault-free cases out of 52 drawn: two
draws made the original fault and did not count), `0 globales` (the function reads none).

The whole module, without a pattern:

```
python3 tools/difftest2.py --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2
```

```
21 copie(s) à tester, 0 reprise(s) du cache ; 2 processus
21 fonction(s) d'origine identique(s), 0 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 2 s (21 testée(s), 0 du cache)
```

Without a pattern, only the lines that are not `OK` are displayed (`-v` to see everything). Three possible verdicts per
copy: `OK`, `ÉCHEC` (failure, with the first case that differs), and "non vérifiée" (not verified): no draw let the
original run without a fault, **nothing was compared**. A function that is not verified is not a correct function; it
needs a realistic state.

## Change

Replace the first fusion with a multiplication followed by an addition, in `MTH3D_M_xDotProductVectorORG`
(`src/mth/mth.c`):

```
sed -i '' 's/    xDot = R3_FMA(p_stA->xX, p_stB->xX, xDot);/    xDot = p_stA->xX * p_stB->xX + xDot;/' src/mth/mth.c
git diff --stat
```

```
 src/mth/mth.c | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
```

Two roundings instead of one. Thanks to `-ffp-contract=off`, clang does not fuse again on its own: the compiled code does
exactly what is written.

## Verify

First with the default number of cases:

```
python3 tools/difftest2.py --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
OK    MTH3D_M_xDotProductVectorORG @ 0x85d00 (50 cas sans faute sur 52 tirés, 0 globales)
1 fonction(s) d'origine identique(s), 0 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 1 s (1 testée(s), 0 du cache)
```

**The bench passes.** The function is wrong, and 50 cases did not see it: the difference between one and two roundings
shows only when the product falls within about half an ulp, and that does not happen in the first 50 draws of the default
seed. Raise the number of cases, as the first proof of this module did:

```
python3 tools/difftest2.py -n 3000 --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
ÉCHEC MTH3D_M_xDotProductVectorORG @ 0x85d00 : 49/3000 ; cas 55 [('p', 1207959736), ('p', 1207961760)] : f1 : original -19025.38671875 / recompilé -19025.390625
0 fonction(s) d'origine identique(s), 1 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 2 s (1 testée(s), 0 du cache)
```

How to read the line: 49 cases out of 3,000 differ; the first is case 55; its two arguments are pointers (`'p'`) into the
test zone; the register that differs is **f1**, the floating-point result; the original returns `-19025.38671875`, the C
`-19025.390625`. The difference is two units in the last place of the mantissa (2 ulp).

Two lessons, which hold for the whole project:

* **a bench that passes says "I saw nothing", not "it is correct".** 50 cases during the work, 200 in `tools/suite.py`,
  many more for a pure floating-point computation function, which costs little;
* **chance does not cover everything.** Inverted conditions (reading a branch test backwards) have often passed the
  random bench. They were found by the bench on **real game states**: snapshots of the memory taken in the original game
  under rppc, replayed function by function (`tools/snaptest.py`), and by the **graft** (`tools/graft.py`), which calls
  any function on the memory of a snapshot. These two benches read `$R3ENV/snap`; this course does not run them, but
  `docs/en/decompilation.md`, "Bench on real game states", and the entry "Graft on a real state" of the section "Status" say
  how.

## Undo

```
git checkout -- src/mth/mth.c
git status --short
python3 tools/difftest2.py -n 3000 --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
OK    MTH3D_M_xDotProductVectorORG @ 0x85d00 (3000 cas sans faute sur 3163 tirés, 0 globales)
1 fonction(s) d'origine identique(s), 0 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 1 s (1 testée(s), 0 du cache)
```

The bench replays the restored version at 3,000 cases: this is the proof that the rollback is complete. Nothing was
written outside `$T`: neither in `build/difftest.json`, nor in the cache.
