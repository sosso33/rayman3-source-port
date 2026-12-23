# Lesson 5 — The AI: a procedure from the table

*[Version française](../05-ia-procedures.md)*

## Goal

Understand how the game executes its behaviors (trees of nodes evaluated by an interpreter), list the procedures that the
title screen runs, and prove that a trace added in `src/` exists only in native: the code the bench compares stays
identical to the instruction.

## Read

* `src/ai/ai.c` in full up to `fn_p_stEvalProcedure` (about a hundred lines): the four table accessors,
  `fn_p_stEvalTree`, the four `fn_p_stEval…`, and the macro `AI_M_NATIVE_MISSING`.
* `src/ai/ai.h`: `tdstNodeInterpret` (`lParam`, `ucType`, `ucDepth`) and `tdstGetSetParam`.
* `src/ai/globals.tsv`: the lines `AI_g_a_stProcedureTable` and `AI_g_ucProcedureResult`.
* `src/ai_fn1/procedures4.c`, `fn_p_stSAV2SaveProcedure`: an example of a procedure that serves several identifiers.

## How the AI executes

The behavior of a character is not compiled code: it is a **piece of data** of the level, an array of
`tdstNodeInterpret` nodes, each with a type (`ucType`), a parameter (`lParam`) and a depth (`ucDepth`) that says where its
arguments stop. The interpreter is small:

* `fn_p_stEvalTree` looks at the type of the node and calls `AI_g_a_fnEvalNode[type]`;
* for a **procedure** node, it is `fn_p_stEvalProcedure` (`0x75310`): it takes the C function from
  `AI_g_a_stProcedureTable[lParam]`, resets `AI_g_ucProcedureResult` to zero, calls it on the nodes that follow (its
  arguments), and returns the node after them;
* conditions, functions and operators follow the same scheme, with their tables.

The procedure table has **876 entries**, but far fewer C functions: one function serves several identifiers and rereads
its own in the node that precedes it (`p_stNode[-1].lParam`). `fn_p_stSAV2SaveProcedure` thus covers identifiers 714 to
732. The entries are in the `#ifdef R3_NATIVE` block at the end of `src/ai/ai.c`; a few are `0` with a comment
`pas en C` (not in C: functions never written, which the data do not call).

In native, `AI_M_NATIVE_MISSING` protects against a null entry: the call is reported once (`R3N_fn_pvMissingAIEntry`,
`port/glue/r3_zones.c`), its arguments are skipped, the result is 0. The bench, for its part, compiles the macro as
empty: the original did not have this guard.

## Run

Take a snapshot of the reference PowerPC assembly, if you no longer have the one from lesson 2:

```
python3 -c "
import sys; sys.path.insert(0, 'tools/native'); import asmdiff
asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('avant')"
```

```
3695 fonctions, 0 fichier(s) en erreur
```

## Change

In `fn_p_stEvalProcedure`, just after the line `AI_M_NATIVE_MISSING(p_fnProcedure, "procédure");`, add:

```c
#ifdef R3_NATIVE
    {   /* tutorial, lesson 05: first call of each procedure */
        static ubiU8 a_bSeen[1024];
        int printf(const char *szFormat, ...);
        if (p_stNode->lParam >= 0 && p_stNode->lParam < 1024 && !a_bSeen[p_stNode->lParam]) {
            a_bSeen[p_stNode->lParam] = 1;
            printf("[proc] %ld\n", (long)p_stNode->lParam);
        }
    }
#endif
```

The declaration of `printf` is not a nicety: the game code includes no system header (lesson 1), and `ai.h` does not
declare `printf`. Without it, the native compilation fails:

```
compiled 319 files, 1 failure(s)
src/ai/ai.c
details: /tmp/r3tuto/build/compile.log
```

with, in `$T/build/compile.log`:

```
src/ai/ai.c:116:13: error: call to undeclared function 'printf'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
```

Note the report: a single file failed, and the script stops before linking.

## Verify

### 1. The bench sees nothing

```
python3 -c "
import sys; sys.path.insert(0, 'tools/native'); import asmdiff
asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('apres'); sys.exit(asmdiff.diff('avant', 'apres'))"
```

```
3695 fonctions, 0 fichier(s) en erreur
0 modifiée(s), 0 disparue(s), 0 nouvelle(s)
```

Zero functions modified out of 3,695: the `#ifdef R3_NATIVE` block does not exist for the bench's target. This is the
safeguard of all the porting passes (`docs/en/decompilation.md`, "64-bit pass and startup, 2026-12-09"): "PowerPC assembly unchanged". To see that
it bites, remove the two lines `#ifdef R3_NATIVE` / `#endif` (keep the rest) and take another snapshot:

```
2 modifiée(s), 0 disparue(s), 0 nouvelle(s)
  MODIFIÉE AI_fn_vFirstInit
  MODIFIÉE fn_p_stEvalProcedure
```

`fn_p_stEvalProcedure`, obviously; but also `AI_fn_vFirstInit`, a neighboring function you did not touch: the new static
variable and the string moved what the compiled code addresses. Put the two lines back, and `asmdiff` returns to
`0 modifiée(s)`.

The random bench confirms, with its limits:

```
python3 tools/difftest2.py --src ai --build $T/ppc --json $T/dt.json --no-cache -j 2 fn_p_stEvalProcedure
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
OK    fn_p_stEvalProcedure @ 0x75310 (3 cas sans faute sur 1001 tirés, 1 globales)
```

**3 fault-free cases out of 1,001 drawn**: a dispatcher that calls a function taken from a table, at an index drawn at
random, makes the original fault almost every time. The `OK` verdict rests on three cases. For this kind of function, the
real proof is that of the `asmdiff` snapshot: the code has not changed at all.

### 2. The game, for its part, talks

```
tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/l05.log R3_NO_VIDEO=1
grep -c '^\[proc\]' $T/l05.log
```

```
80
```

Eighty different procedures in 40 seconds of title screen, without any input. To name them, read the table in the source.
Write this small script to `$T/procnames.py`:

```python
import re, sys
t = open("src/ai/ai.c").read()
corps = re.search(r"AI_g_a_stProcedureTable\[\d+\] = \{(.*?)\};", t, re.S).group(1)
noms = [re.search(r"r3n_(\w+)|(fn_\w+) : pas en C", e).group(1) or "(" + re.search(r"(fn_\w+) : pas en C", e).group(1) + ")"
        for e in re.findall(r"\{[^{}]*\}", corps)]
for ligne in open(sys.argv[1], errors="replace"):
    if ligne.startswith("[proc] "):
        i = int(ligne.split()[1]); print(i, noms[i])
```

```
python3 $T/procnames.py $T/l05.log | head -12
```

```
188 fn_p_stCustomBitsProc
653 fn_p_stAGOProcedure
681 fn_p_stMultiPlayerProcedure
754 fn_p_stSoundProcedureSendRequest
697 fn_p_stGcSetActiveMcSlot
372 fn_p_stSetComputationFrequency
102 fn_p_stMiscProcedure
74 fn_p_stChangeMyComportIntelligenceProcedure
89 fn_p_stLoopKeyWord
384 fn_p_stSetBooleanInArray
90 fn_p_stEndLoopKeyWord
850 fn_p_stR3SetValue
```

In the order of their first call: character bits, an AGO effect, a "multiplayer" procedure (681, one of those that were
missing at the start of the port and blocked the camera of the title screen, `docs/en/portage_natif.md`,
"First games played"), a sound request (754, which you will meet again in lesson 7), a loop
(`LoopKeyWord`/`EndLoopKeyWord`: the control keywords are procedures too)…

To go further without launching the game: `tools/ai_usage.py` lists, in the data of each level, which procedure, function
and condition identifiers the behavior trees use.

## Undo

```
git checkout -- src/ai/ai.c
git status --short
tools/native/build.sh $T/build
```

Keep `$T/procnames.py`: lesson 11 uses it. And do not skip the rebuild: lesson 10 shows the cost of an executable that
kept `[proc]` after the source was rolled back.
