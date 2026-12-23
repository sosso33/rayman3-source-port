# 12. The evidence

*[Version française](../12-les-preuves.md)*

← [Contents](README.md) · previous: [The port](11-le-portage.md) · next: [Open questions](13-questions-ouvertes.md)

---

## In short

The project claims that a C function "does the same thing" as the game's function. This claim is worth only as much as
the way it was verified, and there are several ways, of very different strengths.

1. **The random bench.** The original function, in an emulated PowerPC processor faithful to the G4, and its version
   rewritten in C are executed on the same randomly drawn inputs, then everything they wrote is compared bit for bit. It
   is fast and systematic, but chance reaches rare cases poorly: an inverted condition on a value that chance almost
   never draws goes unnoticed.
2. **The bench on real states.** During a real play session in the emulator, a complete photograph of the memory is taken
   at the entry of a function, then this entry is replayed in both versions. The inputs are then those of the game, not
   those of chance.
3. **The graft.** Any function is called on the memory of such a photograph, with chosen arguments, to reach the branches
   the game did not take during the capture.
4. **The game itself.** Playing the native port and comparing with the original: this is what found the last errors,
   those the first three means let through.

Beside this evidence about behavior, other checks concern form: that the PowerPC machine code does not change during the
move to 64 bits, that the loader produces byte for byte the same image as a reference translator, that the sound decoder
reproduces the original's bit for bit, that a save read and rewritten gives back the same file.

This chapter says what each one proves, and above all what it does not prove.

## In detail

### The rules that make the comparison possible

`docs/en/decompilation.md` ("Recompiled code"):

* **compilation**: `-ffp-contract=off -fno-strict-aliasing -fno-delete-null-pointer-checks -fwrapv`, plus
  `-mno-altivec` for the bench (AltiVec computation is not IEEE). Without `-fwrapv`, clang transformed `--n > 0` into
  `n > 1`;
* CodeWarrior's `fmadds`/`fmsubs` fusions are written explicitly (`R3_FMA`/`R3_FMS`): same result bit for bit on PowerPC,
  ARM64 and x86-64 with FMA. The PS Vita does not have this instruction: the computation is done there inline, in double
  precision, with the same results as the `fmaf` function of its C library (`docs/en/portage_natif.md`, "render thread",
  test 14);
* single precision everywhere; float → integer conversions by `R3_FloatToS32`, saturated truncation like the PowerPC
  instruction;
* no trick that depends on byte order;
* **tolerated differences**: payload and sign of NaNs when several operands are NaN; read of page 0 by the original alone
  (CodeWarrior sometimes moves a read ahead of the null pointer test); endless loops on both sides;
* **ABI**: under CFM, a floating-point argument also reserves an integer register; under SysV it does not. The bench's
  stubs take care of it.

Each function in `src/` is preceded by a comment that starts with the addresses of all its original copies: the bench and
`tools/status.py` use them.

### The random bench: `difftest2.py`

`docs/en/decompilation.md` ("Benches"):

* `src/` is compiled for PowerPC (clang, `-mcpu=7450`) and loaded into the same Unicorn as the original fragment, rppc's
  corrected Unicorn, faithful to the 7447A; decorated names are read by `tools/cw_demangle.py`;
* inputs: a 4 KB test zone (pointers to the zone, small integers, floats with edge cases), arguments according to the
  decorated name, globals read by the function drawn at random; draws repeated until n cases where the original executes
  without a fault; stack, memory and **all registers** reset to zero before each execution;
* bit-for-bit comparison: zone, globals, integer or floating-point result register depending on the return type;
* any call to a function not yet recompiled goes through a stub that calls the original: both versions execute the same
  called code;
* calls through function pointers (`tools/icall.py`) and calls to the system libraries (`tools/imports.py`,
  `tools/platform_handlers.py`, which serves the C library identically, the MSL's `rand` included); the log of calls
  without a visible effect is compared;
* **a draw where only the original faults** is undecidable (input invalid for the original); a fault of the recompiled
  code alone is a failure;
* **a function for which no draw executes without a fault in the original is "not verified"**: nothing was compared;
* **cache** by fingerprint (normalized assembly of the function and its callees, addresses used, signature, bench
  version), **parallel**, reserve of 4 MB of random words. Measurement of 2026-12-08 on four modules: 385 s → 94 s
  cumulative;
* 50 cases by default during work, 200 in `suite.py`, limit of 2 million instructions per execution.

**The results of the suite, over time** (`docs/en/decompilation.md`, sections "Status" and
"Bench on real game states"):

| date | identical | failing | not verified |
|---|---|---|---|
| 2026-12-04 (leaves) | 352 | 0 | — (3 skipped) |
| 2026-12-04 (wave 2) | 979 | 0 | 142 |
| 2026-12-07 (wave 3, AI) | 1,879 | 0 | 265 |
| 2026-12-08 (wave 4) | 2,248 | 0 | 349 |
| 2026-12-08 (wave 5) | 2,579 | 1 | 409 |
| 2026-12-08 (wave 6) | 2,669 | 2 | 448 |
| 2026-12-09 (wave 10) | 2,804 | 3 | 536 (covered in part by the grafts) |
| 2026-12-10 (waves 17 and 18, last full suite) | **2,929** | **3** | — |

The three failures are **all explained** (`docs/en/decompilation.md`, "native loader"):

* `MEC_fn_vDynamicComputeAbsoluteMatrix`: uninitialized memory in the original;
* `GLI_xAdjustCameraToViewport2`: undefined result register left by `sqrt`, passed on by the caller;
* `AGO_vCreateFootStep`: **limit of the bench** — CodeWarrior passes a 16-byte vector by value in four registers, the
  clang build passes a pointer.

### The bench on real states: `snaptest.py`

The capture is a **local** addition to the rppc clone, never pushed (`docs/en/decompilation.md`,
"Bench on real game states"):

* on arming, the first instruction of each targeted function is replaced by a native gateway that takes the snapshot then
  executes the original instruction: no slowdown outside the targeted calls;
* a snapshot contains the registers and all readable pages, stored by content;
* the AI functions can be captured once per **new identifier** of a node: a single function handles dozens of procedures;
* the replay reloads the memory page by page on first access (a function touches a few hundred of the roughly 73,000
  pages), compares the final values of the addresses written **outside the stack**, the native calls and the result
  registers.

**The capture campaigns** (`docs/en/decompilation.md`):

* 2026-12-04: 65 functions captured, 65 identical; two real errors found that the random bench let through (inverted
  conditions in HIE); then 1,124 addresses targeted, **768 functions captured, 738 identical**, six real errors fixed;
* 2026-12-07: 522 more functions captured, 495 identical; capture stopped for lack of disk space;
* 2026-12-08: 670 captured, 560 identical; real differences fixed (material, Direct3D buffers), then two more inverted
  conditions settled by a **trace of the writes** (`R3_TRACE_ADDR`);
* capture of moor_60: 546 snapshots, 138 functions and 101 AI identifiers seen for the first time; replay 330 identical,
  0 failing after the correction of three inverted conditions;
* 2026-12-09: end of the captures after `snap_v12` (wood_19 and its boss: 51 new functions, all identical).

**Why the captures stopped** (`docs/en/plan_capture.md`, "End of the captures"): the plan assigned 728 never-captured
functions to game steps (493 reachable, a part of them only "assumed", 235 unreachable). Of 531 functions targeted by the
steps, 85 were captured; the steps played yielded little (changing level: 2 out of 36; focus: 4 out of 16; death by hits:
0 out of 10), because the action does not take the branch that calls the function. The rest is verified at the bench with
the coverage measurement, and by the playable port.

### Coverage and the graft

`difftest2.py --cov` and `suite.py --cov` measure the share of the original's instructions executed over the draws
completed without a fault. Result after the end of the captures: **355 functions never captured and poorly covered** (not
verified or under 50%) (`docs/en/decompilation.md`).

`tools/graft.py` calls any function on the memory of a snapshot, original then C, with arguments set, multiple cases,
dummy functions and cumulative coverage. In wave 10 (five agents, verification and not writing), the 355 functions are
verified on real states, most of them at 90–100% of the original; for the functions that the data never uses, the state
is **constructed** (AI trees, shooter camera, links, lights). **Twelve inverted conditions** are fixed, which neither the
random bench nor the captures had seen (`docs/en/decompilation.md`, wave 10).

Since then, each new function of waves 11 to 22 is "verified by grafting" (`docs/en/decompilation.md`;
`docs/en/portage_natif.md`, wave 22: 100% coverage of the original outside unreachable code).

### What remains out of reach

* **Dead code.** 402 functions are called only by AI that no level uses, neither Mac nor PC
  (`docs/en/couverture_captures.md`). The capture plan counts 235 unreachable functions, by reason: AI absent from the data
  (70, "established"), non-binarized loading and tools (63), positional sound never called by the port's driver (39),
  absent file formats (16), demos (13, "established"), input keywords (10), debugging (9), error paths (8), variable
  never set (7, "established") (`docs/en/plan_capture.md`, "Unreachable"). They can be verified only at the random bench
  or on constructed states.
* **The recorded demos**: no `Demos\<niveau>\` folder in the Mac and PC installations; about twenty functions can be
  verified only at the random bench (`docs/en/couverture_captures.md`).
* **The native-only functions**: `VIDSPE_fn_vPlayVideoNow` handles `std::wstring` objects that the bench cannot connect
  (`src/vid/vid_play_v14.c`). `AGO3_DigitalScoreDisplay_vDesInit` is "not verified at the bench"; the score screen where
  it is used is confirmed by playing (chapter 6).

### The checks of form

| check | what it guarantees | source |
|---|---|---|
| `tools/native/asmdiff.py` | the PowerPC assembly of each function is identical before and after a porting pass (3,612 functions in wave 15) | `docs/en/decompilation.md` |
| `tools/check64.py` | no **new** 64-bit problem (conversions, truncations); all the `R3_CHECK_OFFSET` hold in i386; run at the end of `suite.py`, about 5 s | `docs/en/decompilation.md` |
| `tools/loader/ldrtest.c`, `ldrcompare.py` | the C loader produces the same image as `translate.py`, byte for byte, on the 62 Mac zones and 62 PC zones, under ASan and UBSan; the same zones in ARMv7 under Vita3K | `docs/en/portage_natif.md`, wave 19 and "Vita port" |
| `walk.py` and the `.ptr` | each relocated word falls in a typed pointer field; no instance rejected | `docs/en/portage_natif.md`, waves 17 to 20 |
| `tools/sound/sndtest.c` | the sounds of the Mac and PC banks (63/63); ADPCM decoder bit-identical to the emulated original | `docs/en/son_banques.md`; `git log`, `1354749` |
| `tools/native/systest.c` | the system layer behaves the same on each platform: 77 checks, no failure on macOS or under Vita3K | `docs/en/portage_natif.md`, "Vita port" |
| `tools/native/rentest.c` | the rendering backends give the same test picture: average difference of 1.1 levels between a real PS Vita and the macOS reference | `docs/en/portage_natif.md`, "GXM rendering for the Vita" |
| `tools/pack/niveaux.py --verifier` | a level converted to the other byte order gives the same native image, converts back identically and is reread without an error | `docs/en/packs.md`, "Byte order" |
| `tools/savetool.py check` | exact round trip on the player's five saves | `docs/en/format_sauvegarde.md` |

### The comparisons of picture and behavior in game

* Rendering: title screen and main menu compared with the rppc captures in 1024 × 768: average difference 4.8 and 2.6 out
  of 255 (`docs/en/portage_natif.md`, Rendering).
* Behavior: many fixes were confirmed by comparing the native port with the rppc snapshots of the original — position and
  heading of Murfy, camera that switches to `ODA_Mario`, sound types of Murfy's wings (chapters 4 to 6).
* Measurements with figures in game: glide converged towards −4.0 m/s; Teensies' dance at about 193 °/s; fists that
  bounce off the stained-glass windows (chapters 5 to 7).
* Play sessions of 2026-12-13 on macOS: end of Intro_10, ledges, voices and black bars of the cutscenes, end-of-level
  score, saving and loading, two powers, introduction movie. **Not tried** at that date: the gamepad, the bosses, the
  mini-games and bonus levels, the photo album, the end-of-level movies in their sequence, the worlds after Wood_11
  (`docs/en/portage_natif.md`, "Games played").
* Frame pacing: `R3_PROF` measures each zone of the tick, and `R3_BENCH` replays the same passage. Two free play sessions
  "cannot be compared to within a few percent" (same document, "Smoothness on Vita, first pass").

### What a bench proves, and what it does not prove

* **Identical at the random bench** means: identical on the draws where the original executes without a fault. It is not a
  proof of equivalence. The agents' lessons (`docs/en/decompilation.md`, wave 5): the random bench lets through inverted
  conditions on rare values; `GlobalAlloc` returns 0 there, and the memory manager is tested there only on its error path;
  structures passed by value are not handled.
* **Identical on a real state** means: identical on the inputs that the game really supplied during the capture, for the
  branches taken. `snaptest` **does not compare the stack**: a result written to the caller's stack escapes it. This is
  how the inverted condition 86 got through (`docs/en/portage_natif.md`, "Camera frozen sideways after the Intro_15 cinematic, black triangle at the bottom of the screen during the tutorial").
* **The errors that exist only in 64 bits** (partial views, hard-coded sizes) are invisible to both benches, which execute
  32-bit PowerPC code. Only the native game, ASan and the static assertions reveal them.
* **The errors specific to a compiler** escape them too. An array declared with a single element worked with clang; GCC
  deduced from it that the loop stopped at the first one, and the camera was destroyed at level change on PS Vita
  (chapter 6).
* **A reference shares the errors of what it was used to write.** The 62 zones of the loader were identical to
  `translate.py`, which had the same two holes in 32 bits: only the running game showed them (chapter 3).
* **An emulator is not the console.** Vita3K played movies that the console refused and does not limit memory as it does;
  its timings say nothing about the real machine (`docs/en/portage_natif.md`, "Vita port" and
  "The game on Vita").
* **The errors found by playing** show the limit: the table in chapter 4 counts several of them, all of which slipped
  through the random bench, and some through the captures.
* **A difference specific to the bench** is not a failure: copies of stack never initialized by the original, undefined
  register left by a library function. They are named one by one in `docs/en/decompilation.md`.
* **A bug of the original taken for an error, or the reverse**: the independent audit of 2026-12-08 reread the 46 entries
  of `docs/en/bugs_originaux.md` in the assembly; two were wrong, and an inverted condition of the C had been taken for a bug
  of the original (`docs/en/decompilation.md`). Two other entries were removed for the same reason in wave 6.

## Where it lives

| | |
|---|---|
| the random bench | `tools/difftest2.py`, `difftest.py`, `suite.py`, `benchcache.py`, `icall.py`, `imports.py`, `platform_handlers.py`, `cw_demangle.py`, `pefemu.py`, `pefreloc.py`, `build_unicorn_g4.sh` |
| the bench on real states | `tools/snaptest.py`, `graft.py`, `snapindex.py`; capture in the local rppc clone (`darwin-user/process.c`, outside the repository); snapshots in `$R3ENV/snap*` |
| progress | `tools/status.py`, `build/difftest.json`, `build/suite/bilan.txt`, `build/a_verifier.tsv` |
| coverage and the plan | `tools/uncaptured.py`, `tools/ai_usage.py`, `tools/plan_capture/`, `docs/en/plan_capture.md`, `docs/en/couverture_captures.md` |
| the checks of form | `tools/native/asmdiff.py`, `tools/check64.py`, `tools/loader/ldrtest.c`, `ldrcompare.py`, `tools/sound/sndtest.*`, `tools/savetool.py` |
| the port's benches | `tools/native/systest.c`, `tools/native/rentest.c`, `tools/loader/vita3k_ldrtest.sh`, `tools/native/vita3k_systest.sh`, `tools/native/vita3k_rentest.sh`, `port/r3_prof.c` |
| the analysis tools | `tools/disas.py`, `fundump.py`, `leafdump.py`, `survey.py`, `reach.py`, `tb_names.py`, `ppcdis.py` |
| the original | `tools/rsession.py` |
| the findings | `docs/en/decompilation.md` ("Recompiled code", "Benches", "Bench on real game states", "Status"), `docs/en/bugs_originaux.md` |

## What is not established

* **The state of the bench after 2026-12-10** has no summary: `docs/en/decompilation.md` ("Status") says that waves 21 and 22
  and the native fixes were verified function by function, "without a new full suite".
* **The "dead keyboards" of rppc** in window mode: cause not found.
* **The 536 functions not verified at the random bench** (wave 10) are "covered in part" by the grafts: the exact share is
  not given.
* **The entries of `docs/en/bugs_originaux.md` §1** have not all been observed in game; those that are verified only at the
  random bench "remain to be confirmed on captures".
* **No picture comparison in game** (outside the title and menu) and no automatic comparison of behavior between the native
  port and the original exist in the sources read (the rendering bench compares the backends with each other, not with the
  original game): the confirmations in game are made case by case.
