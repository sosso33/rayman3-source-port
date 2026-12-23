# Functional decompilation of Rayman 3 (Mac 1.0.2): method, benches and log

*[Version française](../decompilation.md)*

(Former `README.md` of the repository. Presentation, building and launching: [`../README.fr.md`](../../README.md).)

Goal: C code whose behavior is equivalent to the game's, verified against the original Mac PowerPC executable
running in rosetta-ppc (rppc). Basis for reading: the Mac version (symbols, byte-swap templates).
Context and decisions: the author's working notes (`NOTES.md`, `FAQ.md`, `ANALYSIS.md`), outside the repository.

## Why the Mac PowerPC version rather than Windows

Rayman 3 first came out on PC (Windows, x86, 2003). The Mac version is a port by Zonic (published by Feral,
late 2003): the same C code of the Ubisoft engine, recompiled for PowerPC with CodeWarrior, sitting on compatibility
layers (`IndirectX` imitates DirectX 8, `Macdoze` imitates Win32). The game logic is therefore the same; only
display, sound and input go through these layers. The original plan (`NOTES.md`, 2026-10-13) made
the Mac a mere dictionary of symbols and Windows the reference. On 2026-12-04, Mac 1.0.2 became the complete
basis (reading **and** behavior reference), for four reasons:

- **Names**: the Mac executable keeps ~6,700 function names in the main fragment, ~2,500 of them from the engine,
  decorated CodeWarrior-style, therefore **with the parameter types** (`fn_p_stEvalTree__FP20HIE_tdstSuperObject_…`).
  The Windows executable has only ~200, without types. The signatures of the C code and the bench's argument
  realignment come directly from them.
- **Structures**: the port contains "byte-swap templates" that describe, field by field, each
  structure read from disk (215 structures, 1,425 fields: `include/r3_templates.h`): layouts and field
  names that Windows gives nowhere.
- **Verification**: the PowerPC binary runs in full in rppc (below), and each of its functions can
  be executed in isolation under Unicorn, with an emulated processor faithful to the G4 and a simple ABI (CFM), then
  compared bit for bit with the recompiled version, on random inputs or on states captured in the middle of a game. On
  the Windows side, the code would have had to be injected into the game under CrossOver, with no way to compare
  function by function reproducibly.
- **The code produced is portable**: it is ordinary C, without assembly or dependence on PowerPC; the compilation
  rules (below, "Compilation rules") make it exact on ARM64 and x86-64 too.

Known limits:
- the behavior reference is the pair Mac exe 1.0.2 + Mac data (build of December 2003, engine compiled in
  April 2004), not the PC of February 2003: content differences between builds remain possible (see below);
- floats follow the PowerPC (single precision, `fmadds` fusions) and not the PC's x87: a physics computation may
  differ from the Windows version in the last bit;
- the code specific to the port (IndirectX and Macdoze layers, Mac game loop) is not engine code: it is
  recompiled only where the engine depends on it.

## rppc (rosetta-ppc)

`rppc` is the user's emulator, a personal project (private repository `sosso33/rosetta-ppc`): it recreates
"Rosetta 1" on an Apple Silicon Mac, that is, it launches a Mac OS X 10.4/10.5 PowerPC application like a
native application. Principle:
- the whole PowerPC process is emulated (the application, the PowerPC dyld, libSystem, Carbon, AppKit, QuickTime…),
  from a Mac OS X 10.4.11 root copied from an iBook (`$R3ENV/guest-root`);
- the processor is Unicorn (QEMU), corrected to behave like the G4 (PowerPC 7447A) and verified by differential
  tests against a real iBook;
- calls to the kernel (system calls, Mach messages) are not emulated but converted to the host's macOS
  kernel ("darwin-user" layer, modeled on QEMU's linux-user mode);
- the window server (CGS) and the font server (ATSServer) run facing a viewer on the host;
  OpenGL goes through natively via gateways (reserved instruction, opcode 1 + number).

This project uses it in three ways:
1. **running the original game** (`tools/rsession.py`), playing it, and checking that everything works;
2. **taking snapshots** (registers and all memory) at the entry of the recompiled functions during a
   game, for `tools/snaptest.py`. This capture is a **local** addition, never pushed to the rppc repository:
   clone in `$R3ENV/rosetta-ppc` (see "Bench on real game states");
3. **the benches' processor**: `tools/build_unicorn_g4.sh` builds rppc's corrected Unicorn, which both benches
   load instead of the standard Unicorn (`fctiw`, FPSCR, AltiVec…).

## Environment

The guest root and rppc require symbolic links and Unix permissions, which the working disk (exFAT) lacks:
they live in an APFS image, `r3env.sparsebundle` (40 GB at most). Throughout the documentation, `$R3ENV` denotes its
mount point. The tools in `tools/` read the environment variable `R3ENV`; without it,
they use `/Volumes/r3env`:

```sh
export R3ENV=/Volumes/r3env
hdiutil attach r3env.sparsebundle -nobrowse -mountpoint $R3ENV
```

| Path | Content |
|---|---|
| `$R3ENV/guest-root/` | Mac OS X 10.4.11 PPC root (copied from an iBook, with `commpage-10.4.11.bin`) |
| `$R3ENV/rosetta-ppc/` | clone of `sosso33/rosetta-ppc` (commit e4c329e), built in `build/` |
| `$R3ENV/install/` | Vise installer from CD 1 (forks extracted), partial copy of CD 1, sound from CD 2, videos from CD 3 |
| `$R3ENV/pc/` | GOG version extracted by innoextract: `Rayman3.exe` (SHA-256 `64deefd3…`, the one in `ANALYSIS.md`), `Gamedatabin/`, `videos/` |
| `$R3ENV/run/` | logs and snapshots of the current session |

Building rppc: `cmake -S . -B build -G Ninja && ninja -C build` in `$R3ENV/rosetta-ppc`.
Tools installed through Homebrew: `hfsutils` (CD 1 and 3, HFS standard), `innoextract` (GOG installer).
CD 2 is HFS+: `hdiutil attach -readonly` is enough.

## Tools (`tools/`)

| Script | Role |
|---|---|
| `rsession.py` | off-screen rppc session (CGS server + ATSServer): `start`, `launch CHEMIN [VAR=val] [--trace]`, `snap`, `input`, `stop` |
| `pefreloc.py` | PEF container: decompressed pidata, relocations of the data section, imports, exports, main/init vectors |
| `pefemu.py` | loads a relocated PEF into Unicorn (PPC 32 BE) and executes an isolated function (imports → `li r3,0 ; blr`) |
| `templates.py` | executes `__sinit__Rayman3ByteSwap_cpp`, decodes the templates → `include/r3_templates.{h,json}` |
| `hfs_extract.py` | recursive copy of a folder from an HFS standard volume, with forks and type/creator |
| `cmp_data.py` | compares two data folders (Mac / PC) |
| `savetool.py` | `.sav` saves: `dump F.sav [--json] [--pc]` (content in clear: header, scores, resume level, options, AI fields), `write E.json S.sav` (re-encodes, key kept: output identical to the byte if nothing is modified), `check F.sav…` (round trip); format: [`docs/en/format_sauvegarde.md`](format_sauvegarde.md) |

Launch with `python3` (not `-I`: capstone and unicorn are in the user's packages).

## Installing the game in the root (`/Applications/Rayman 3/`)

- CD 1: Vise installer **launched in rppc**. It asks for CD 2 after 126 items; stopping it **erases**
  everything: the saved partial copy (`install/Rayman 3 (CD1 partiel)`) was restored.
- CD 2 = `World/Sound` (sound), copied as is into `Data/GAMEDATABIN/World/Sound`.
- CD 3 = `Videos` (QuickTime, mp3, smil), copied into `Data/Videos` (path read by the game; failing that, it looks for
  the volume `Rayman 3 CD 3/Videos`).
- `Rayman 3` = executable 1.0.2 NoCD (`../mac/Rayman 3.app`, SHA-1 `e37ed046…`); `Rayman 3 (1.0 CD)` = the one from the CD.
- Absent and optional: `Data/UbiSoft/Ubi.ini`.

## Mac and PC data: same format, not the same bytes (measured on 2026-12-04)

- The Mac `.lvl/.ptr` are **already big-endian** on disk (header `00 00 00 38` versus `38 00 00 00`).
- **Different builds**: Mac `fix.lvl` dated "Tue Dec 9 19:09:49 2003", PC "Thu Feb 20 15:01:58 2003"; the
  Mac levels are slightly larger (often +700 to +1,000 bytes, `tower_30.lvl` +157 KB).
- Files of the same size (`transit.lvl`): after a field-by-field byte swap, ~94% of the words match; the
  rest = different internal pointers.
- 126 identical files (sounds); textures: `tex16.cnt`/`tex32.cnt` (Mac, one file) versus `_1`/`_2` (PC).
- Consequence: the behavior reference is the pair Mac exe 1.0.2 + Mac data. The structures
  (templates) hold for both; content differences between builds remain possible.
- **Same structure layout** (`tools/cmp_struct.py` (approximate figures: it compares file offsets, +4, with zone offsets), 59 `transit.lvl` of the same size, 464,627 words):
  94.4% of the words equal up to byte order, 0.5% pointers; the rest is content at the same place
  (floats within 1 ULP, a few values: menus 512 × 384 on Mac versus 320 × 240 on PC, counters).
  The large levels, of different sizes, could not be realigned by `tools/cmp_resync.py` (to be resumed).
- **The loader swaps nothing**: `MNC_fn_pcLoadAreaWithAllocator` (Mac) reads `.lvl` and `.ptr` as they are
  (first word = number of pointers to resolve later; then relocations `(bloc, décalage)`; then 16-byte
  "to resolve" entries). Trial: Mac exe + PC `.lvl/.ptr` → fault at 0xff97551c during loading.
  PC data kept in `install/GAMEDATABIN (essai PC)`.
- Detecting the byte order: trivial (first non-zero word of `fix.lvl`: `0x36c` or `0x6c030000`).
  But the conversion is not a simple swap of words (8- and 16-bit fields, strings): it must be
  guided by the types (templates) — this is what `CByteSwap::ApplyTemplate` does.

## Structures (`include/r3_templates.h`)

215 structures, 1,425 fields, with types, arrays and counters (e.g. `d_stListOfPoints` counted by `xNbPoints`).
Format and semantics: header of `tools/templates.py` (read in `CByteSwap::ApplyTemplate`, ZonicLib 0x94130).
**Indicative only: the code is authoritative.** Differences found while recompiling:
- `GEO_tdstGeometricObject`: `d_stListOfElements` (+0x14) absent, everything after it shifted by 4;
- `SECT_tdstSector`: the anchored lists (first, last, count: 12 bytes) count as one pointer there;
- enums of type `0x23` counted as 0 bytes until 2026-12-04 (fixed: 4 bytes): `MAT_tdstTransformation`
  is 0x54 bytes, and all the structures that contain one were shifted;
- signs: `SECT` `cCurrentActivity`/`cWantedActivity` and `IPT_tdstEntryElement.lState` are signed in the code.
The module headers (`src/*/*.h`) give the verified layout, with `R3_CHECK_OFFSET` checks.
**A single definition per structure**, in the header of the module that owns it; the types shared by many
modules are in types-only headers (`*_types.h`, no prototype: the modules still redeclare
the functions of the others with their own parameter types, which prevents including just any `.h`):
- `src/gam/gam_object.h`: engine object `tdstEngineObject` and its blocks (`tdstStandardGame`, `tdst3dData`,
  `tdstDynam`, `tdstMSWay`, `tdstMSLight`, `tdstMSSound`, `tdstMicro`, `tdstSectInfo`), states, families, object
  tables, channels (`tdstAChannel`), animations and secondary animations, "always" objects, platform
  links (`tdstSuperObjectLinks`), events; macros `M_hEngineObject`/`M_hStdGame`;
- `src/gam/gam_engine_struct.h`: engine structure `tdstEngineStructure` (`GAM_g_stEngineStructure`, the only name of
  data+0x275558), camera list (`tdstNodeCamera`), `tdstViewportManagement`, languages;
- `src/ai/ai.h`: nodes (`tdstNodeInterpret` with `uwNodeToSkip`, `ucDepth`), values (`tdstGetSetParam`, types
  `AI_C_eGetSetType…`, node types `AI_C_ucNodeType…` verified on the table `AI_g_a_fnEvalNode`), trees, macros,
  behaviors, action table, intelligence, design variables, `AI_tdstAIModel`, `AI_tdstMind`,
  `tdstBrain`, character lists;
- `src/cs/cs_types.h` (collision set, zones, activation lists), `src/cam/cam_types.h`
  (`tdstCineinfo`, `tdstInternalStructurCineinfo`), `src/dnm/dnm_types.h` (`DNM_stDynamics`, report
  `DNM_tdstReport`, obstacles), `src/wp/wp_types.h` (waypoints, graphs);
- `GLD_tdstViewportAttributes` (`src/gld/gld.h`), `GEO_tdstColor` (`src/geo/geo.h`), `MAT_tdstTransformation`
  (`src/mat/mat.h`), `tdstCheapCharacterList` (`src/hie/hie.h`).
Still duplicated (partial views of the same structure under different names): sectors (`SECT_tdstSector`
versus `GAM_tdstSectorView`, `AI_tdstSector`, `AI_tdstSectorView`, `RAY_tdstSector`, lists in `sct.h` and `cam.c`),
GLI camera (`GEO_tdstCullingCamera`, `GLD_tdstCamera_`, tags `GLI_tdstCamera`/`GLI_tdstCamera_` and
`GLI_tdstLight`/`GLI_tdstLight_`), collision objects (`AI_tdstCollideObject`, `AI_tdstCollideObject_` versus
`COL_tdstCollideObject`), cinematics (`tdstCineView`, `AI_tdstCine` versus `CINE_tdstCineActor_`), memory
blocks (`Mmg_tdstBlockInfo`, `tdstBlockInfoPriv`), microphones (`tdstMicroList` versus `GAM_tdstMicroInfo`).

## Recompiled code (`src/`) and differential bench

**Bugs of the original code**: the reference code reproduces them faithfully (`sic` comment or explanation in the
source). They are listed in [`docs/en/bugs_originaux.md`](bugs_originaux.md) (logic errors, reads of
uninitialized memory, returned values that do not match the name, remnants of other versions), to be kept up to date at
each wave.

- One folder per module (`src/mth`, `src/hie`, `src/geo`, `src/col`…). Before each function, a comment that
  starts with the offsets of all its original copies (`/* 0x3a3b0 0x67b20 … : rôle */`): the bench and
  `tools/status.py` use it.
- `src/platform/r3_base.h`: base types, `R3_FMA`/`R3_FMS`, float bits, `R3_CopyWord`,
  `R3_FloatToS32` (saturated truncation like `fctiwz`), `R3_MemMove`, `R3_CHECK_OFFSET`.
- `src/platform/r3_globals.tsv`: register of the named global variables (offset in the data section
  or `code:` for a constant of the code section).
- **Readability**: at equal exactness, C that a human reads without the assembly alongside — explicit names
  ("supposé", assumed, when the role is guessed), named constants, structures rather than pointer arithmetic,
  one line saying what the function does, a short comment when a construct is there only for fidelity.
- **Compilation rules** (all compilers): `-ffp-contract=off -fno-strict-aliasing
  -fno-delete-null-pointer-checks -fwrapv` (+ `-mno-altivec` for the bench: AltiVec computation is not IEEE).
  `-fwrapv`: CodeWarrior computes modulo 2³²; without this option, clang turned `--n > 0` into `n > 1`
  ("undefined" signed overflow).
  - CodeWarrior's `fmadds`/`fmsubs` fusions are written explicitly (`R3_FMA`/`R3_FMS`, operands in
    the order FRA, FRC, FRB): same result to the bit on PowerPC, ARM64 and x86-64 with FMA.
  - No TBAA: CodeWarrior did none, and clang otherwise reorders accesses that overlap.
  - Single precision everywhere; float → integer conversions through `R3_FloatToS32` (the C conversion out of
    range is undefined, and differs between ARM64 and x86).
  - No trick that depends on byte order (read the field, not a byte of a word).
- **Differences tolerated** by the bench:
  - payload and sign of NaNs when several operands are NaN (the PowerPC propagates the first operand,
    clang commutes additions; not portable in any case);
  - read of page 0 by the original alone: CodeWarrior sometimes moves the read of a field ahead of the null
    pointer test; the C does the test first;
  - endless loops on both sides (circular linked lists drawn at random).
- **ABI**: under CFM (AIX type), a float argument also reserves an integer register
  (`MulScalarMatrix(dst, s, src)`: `src` in r5); under SysV (clang), it does not (`src` in r4). The bench's stubs
  take care of this.

### Benches

`tools/difftest2.py [-n CAS] [--src mod,…] [--build DIR] [--json FICHIER] [-j PROCESSUS] [--no-cache] [-v] [MOTIF…]`
(main bench):
- compiles `src/` for PowerPC (clang `--target=powerpc-unknown-linux-gnu -mcpu=7450`, linked at 0x30100000) and
  loads it into the same Unicorn as the original fragment; **Unicorn from rosetta-ppc, faithful to the 7447A**
  (`tools/build_unicorn_g4.sh` → `build/unicorn-g4/`, loaded automatically: `fctiw`, FPSCR, AltiVec…);
- random inputs: 4 KB test zone (pointers into the zone, small integers, floats with edge cases),
  arguments according to the decorated name, globals read by the function drawn at random; draws repeated until
  n cases where the original executes without a fault; stack and test memory reset to zero before each execution;
- compares bit for bit zone, globals, r3 (over the width of the return type) and f1; the return type comes from
  the Hungarian notation, and for "x" from what the original really writes (f1, r3 or nothing); when the
  C definition contradicts it on the nature of the result (real in f1 / integer or pointer in r3), the C type
  wins (`int2dB` returns a real without a prefix, `INT_fn_xTrinomeResolution` a count despite its "x");
- a draw where **only the original faults** (random pointer read, often by a read without effect that
  clang removes or delays) is undecidable, like a fault on both sides: invalid input for the original; the
  verdict rests on the draws where the original executes without a fault (count `orig_faults` in the JSON). A fault
  of the recompiled code alone remains a FAILURE;
- **cache** (`tools/benchcache.py`, `build/bench_cache/`): an original copy is replayed only if its fingerprint
  has changed: normalized assembly of the recompiled function and of all the recompiled functions it calls
  (constants and strings by their content, internal labels renumbered: a comment or a modified neighboring function
  does not count), addresses of the original globals and functions used, signature, compared return
  register, globals drawn, number of cases, seed, and bench version (content of its tools: any
  change to the bench replays everything). `--no-cache` replays everything. Reused results are marked `[cache]`;
- **parallel**: compilation once, then the copies are distributed over `-j` processes (fork; default: cores
  − 1), the longest first (duration of the last run, field `secs` of the JSON), a new process per copy;
  `BUILD/en_cours/<pid>` names the function in progress in each process;
- **number of cases**: 50 by default during work, 200 in `suite.py`; a cached result obtained with at
  least as many cases is reused;
- **speed** (measurement of 2026-12-08 on geo, col, cam, hie: 385 s cumulative → 94 s): the test zone and the
  globals are taken from a 4 MB reserve of random words generated once (fixed seed), instead of
  1024 Python draws per case (88% of the time); the recompiled version is not executed when the original
  faults or reaches the limit (undecidable draw). Limit of one execution: 2 million instructions
  (`R3_BENCH_LIMIT=instructions:N`, or `temps:MICROSECONDES`: Unicorn's instruction count costs one hook
  per instruction, without measurable effect on these modules). Fields of the JSON: `secs`, `limits` (executions stopped
  by the limit), `secs_limits`;
- **memory safeguards**: memory copies by the handlers (`memset`, `memmove`…) in 64 KB blocks (a random
  size went up to 4 GB and filled the swap), call log capped at 20,000 entries,
  copy abandoned as ERROR beyond 2 GB;
- any call from the recompiled code to a function not yet recompiled goes through a generated SysV → CFM stub,
  which calls the original: both versions execute the same called code.
`tools/difftest.py`: version without globals or calls (common library of the previous one).
`tools/suite.py [-n CAS] [-j MODULES] [--jt PROCESSUS] [--no-cache]`: the whole recompilation at the bench, module by
module (calls between modules go to the original), `-j` modules at a time (default 3), each on `--jt` processes; end:
merged cache → `build/suite/bilan.txt`, logs per module, `build/difftest.json`.
`tools/tb_names.py --write`: rebuilds `build/functions.tsv` (IDA export, kept as `functions.tsv.ida`) from
CodeWarrior's traceback tables (16-bit length then ".decorated_name" after the code of each function):
IDA had merged 514 functions with their neighbor and left names empty ("?", `sub_…`) or truncated; 6,240 →
6,754 functions. To be rerun after any new IDA export. The calls to 0x28FD70/0x28FDC0 (save and
restore of floats f14-f31 by the compiler) are annotated by `fundump.py`: nothing to write in C.
`tools/ai_usage.py [--data DOSSIER] [--le]`: AI identifiers (procedures, functions, conditions…) used by
the behavior trees of each level (`build/ai_usage.json`; tables read in the fragment:
`build/ai_idmap.json`). `tools/uncaptured.py`: for each function written without an in-game capture, by which path the
game can call it (engine, common AI, level AI, AI absent from the data); summary and capture advice in
[`docs/en/couverture_captures.md`](couverture_captures.md).
`tools/fundump.py [--indirect] [--imports] MODULES`: functions to write (calls and globals annotated, callees
first; indirect calls with `--indirect`, library calls with `--imports`; module `-`: functions without a
prefix, mostly the AI).
**Calls through function pointers** (`tools/icall.py`, both benches): the code remains ordinary C (`p_fn(…)`);
at the bench only, its assembly is altered: `bctrl` → `bl __r3_icall` (recompiled function: direct jump;
CFM transition vector of the game: arguments realigned SysV → CFM according to the decorated name of the target, r2 = TOC of
the vector), and the address of a function (`@ha`/`@l`, `.long`) → `__tv_NOM`, transition vector of the original, so
that the pointers stored or compared are the game's. `__r3_icall` is in the recompiled image (a distant `bl`
would go through a linker trampoline that overwrites CTR).
**Calls to system libraries** (`tools/imports.py`, `src/platform/r3_port.h`): the code calls the
C library by its standard names (prototypes in `r3_port.h`, compiled without system headers), the
C++ operators through `R3_New`/`R3_Delete`…, the port's Win32 services by their name; `BlockMoveData(source,
destination, taille)` is written `R3_MemMove(destination, source, taille)`; static methods of the port's C++ classes
(`CByteSwap::ByteSwapDataBlock`, `ApplyTemplate`, `fread`, `MacDoze::_unlink`) through `R3_ByteSwapDataBlock`,
`R3_ByteSwapApplyTemplate`, `R3_ByteSwapFread`, `R3_Unlink` (aliases in `imports.ALIASES`). Bench on real states: call of the real
function of the Mac version present in the snapshot; for `sprintf`/`printf`/`sscanf`, arguments realigned according to the
format string (under CFM a variable double also occupies two integer words; verified against the real `sprintf`).
Random bench: same import code as the original (served in Python if it has a handler, otherwise `li r3,0`), and
**log of calls without visible effect compared** (name and known arguments, `imports.ARGS`; an argument that points
into a constant, code section of the original or recompiled image, is compared by its text: a string
literal of the C is not at the address of the game's, so it is written normally in C). `tools/platform_handlers.py`: C library (memory, strings, MSL's `rand`, mathematics) served
identically to both versions.

Reliability of the bench (corrected over the course of wave 2): original code, import codes and recompiled code
read-only; emulator stack at 0x5C000000 (outside the values of the floats drawn at random); data pages written
restored (including by the Python handlers); test memory and entire stack (1 MB) reset to zero;
result of a Python import handler kept (before 2026-12-08, the `li r3,0` of the import code overwrote it:
`strlen`, `memset`, `rand`… returned 0 on both sides); arguments beyond
8 words on the stack (both ABIs) and up to 13 floats; only the globals read by the function drawn at
random. **A function for which no draw executes without a fault in the original is "unverified"**
(nothing was compared): it needs a realistic global state (in-game captures, to do).
Cumulative results in `build/difftest.json`; `tools/status.py`: progress per module.

### Bench on real game states (`tools/snaptest.py`)

Capture in rppc (local addition to the rosetta-ppc clone, `darwin-user/process.c`, not pushed):
`RPPC_SNAPSHOT_PC=adr,…` (guest addresses = 0x0100e4c0 + offset in the code section; the container is loaded
at 0x0100e000, its code section 0x4c0 further on), `RPPC_SNAPSHOT_DIR`, `RPPC_SNAPSHOT_MAX` (snapshots per address),
`RPPC_SNAPSHOT_ARM=FICHIER` (capture armed only when this file exists: you arm it once in the desired level),
`RPPC_SNAPSHOT_EXPECT=adr:mot` (armed from launch: wait until this word of the game code is loaded),
`RPPC_SNAPSHOT_BYNODE=adr,…` (AI functions taken once per **new identifier**: type and parameter of the
node preceding the one received in r4, at most `RPPC_SNAPSHOT_NODEMAX`, 64; a single function handles dozens of
procedures), `RPPC_POKE_AT=pc` + `RPPC_POKE=[r2+]adr:texte[;…]` (at the first entry into pc, writes texts into
memory; trial of `-level:`, without useful effect: the Mac port does not fill in the command line).
On arming, the first instruction of each targeted function is replaced by a native gateway (opcode 1, code
0x40000 + k) that takes the snapshot then executes the original instruction in a relay (0x60000000, return through `ba`):
no slowdown outside the targeted calls (Unicorn's hooks slowed the whole game down). The dumped
pages carry the original instructions.
**Scripted keys: "Enter" and "Escape" must carry their character** (`keydown 36 13`, `keydown 53 27`):
without it, the game ignores the key (probable cause of the "dead keyboards" below, to be checked). They are processed
~10 s late during a capture.
Windowed mode (`start --visible`): after a long freeze (wave of snapshots), the game may stop reading its stream
of CGS events (keys received by the server, no longer processed); cause not found (re-sending of notifications after a partial
read and a cap of 1080 bytes per reply added in `cgs.c`, without effect in this case). Off screen, scripted
keys get through: captures driven by script (one key at a time, ~4 s wait: the game processes them late).
Each snapshot: registers (including `cthread_self`) and all readable pages, stored by content
(`$R3ENV/snap/pages/`, an identical page is written only once).
Replay: memory reloaded at the same addresses and permissions, page by page on first access (a function touches a few
hundred of the ~73,000 pages); writable pages compared with the snapshot after each execution (the writes of
`stwcx.` escape Unicorn's hook); original commpage of the iBook in place of rppc's
(native gateways); fast traps 0x7FF1/0x7FF2 served; native gateways (OpenGL) recorded with their real
arguments (signatures from rppc's `thunks/gl_dispatch.inc`, CFM rules, 64 bytes pointed to for a pointer), return 0;
library calls of the recompiled code to the snapshot's real library. Comparison: final values of the
addresses written outside the stack, native calls, r3/f1. Equivalences: an address of the current stack copied into memory or
passed to OpenGL (SysV and CFM frames of different sizes).
Game save used (level where Rayman is fully controllable): `$R3ENV/install/sauvegardes/`.
Keys (the game's Options > Keyboard page): jump C (8; held in the air: glide), punch Space (49; held:
charged punch), aim Ctrl (59), look X (7), roll W, menu Escape.

- **Wave 9** (4 agents): `PLD_fn_vLoadLevel` (listing for the native loader in `docs/en/portage_natif.md`),
  `SCT_fn_vSendSectorWhereIAmToViewportWithMirror`, `fn_MarioMode`, `AGO_vAddParticle`, `AGO_vProcessPart`,
  `fn_vManageMenu2D`, 3D animation (`fn_vComputeGeometricJobs`, `fn_vComputeDeformation`,
  `fn_vComputeNewVerticesForNode`), `GLI_xSendListToViewport`, `shw_fn_vInternalDrawShadow` and two GLI buffer
  functions; all verified on constructed cases (block coverage). The game code now leaves only
  functions that call C++ (usnd, CMacGame, MacDoze), dead code and `DEMO_fn_vReadAndTreatAllExtendedFlag`.
- **Wave 8** (5 agents, very large functions split into helpers, also verified on cases constructed by hand:
  fake Direct3D device, stubs that log, block coverage; tools in the session's
  scratchpad): `fn_BackMode`, GLI texture selections and render states, `PLA_fn_vDoFrame`,
  `fn_vLaunchEngineCinematics`, 2D menu pages, `MEC_p_stDynamicsBaseMechanics`,
  `MEC_fn_vGroundObstacleManagement`, AGO2 particles, collisions between characters. Six errors from previous
  waves fixed (including `MEC_fn_bCollision`, which discarded every ordinary obstacle); stub: floats
  beyond f8. Remaining: `PLD_fn_vLoadLevel`, `fn_MarioMode`, `fn_vManageMenu2D`, 3D animation
  (`fn_vComputeGeometricJobs`…), `AGO_vAddParticle`, `AGO_vProcessPart`, `GLI_xSendListToViewport`, shadows.
- **Bench, 2026-12-09**: the words relocated to code (switch jump tables, function pointers) are no
  longer drawn at random in the globals' zones (201 functions concerned: their switch cases jumped
  anywhere); calls to a function of the original with an undecorated name ("extern "C"", e.g.
  `MAT_fn_bHasScale`) are hooked up according to the C prototype (`difftest.c_param_kinds`) instead of a `trap`, at the bench
  as in replay. Still not handled: structures passed by value.
- **64-bit check** (`tools/check64.py`, also launched at the end of `suite.py`, ~5 s): compiles src/ for
  x86_64 and arm64 (pointer ↔ integer conversions, truncations, `_Static_assert`) and for i386 (the `R3_CHECK_OFFSET`
  must all hold). The known 64-bit problems are in `tools/check64_base.txt` (229 when the tool was
  created, 237 at the start of wave 15, 6 after it, 3 since wave 18, all in `src/mnc/mnc.c`); any NEW problem is
  a failure. After a fix, `--update` rewrites the list.
- **Mac and PC data** (`docs/en/donnees_jeu.md`, `docs/en/portage_natif.md`, tools `tools/donnees/`: reading
  .lvl/.ptr, Mac/PC alignment, .cnt archives, GF images, search for 64-bit dependencies): a single layout
  difference between the Mac and PC levels (path in the header, 1024 versus 260 bytes), the rest is content
  rebuilt for the Mac; .cnt, GF and sounds little-endian on both. The code compiles in 64 bits since
  waves 15 to 18 ("64-bit pass", below); 3 known conversions remain, in `src/mnc/mnc.c`.
- **Capture moor_60** (`snap_v7`, 546 snapshots, generated save `build/sav_samples/M60.sav`, capture by AI
  identifier): 138 functions and 101 AI identifiers seen for the first time; replay 330 identical, 0 failing
  after fixing three inverted conditions: `fn_p_st3DProc` (flag r22 = ABSOLUTE vectors, not local; and
  procedure 172), `fn_p_st3DFunc` (roles of identifiers 299/300 and 302 swapped), `PLA_fn_vCreateAndInitHeaps`
  (call through pointer only if the word +4 is NULL; the C was calling itself back).

- **End of in-game captures, 2026-12-09** (after `snap_v12`, wood_19 and its boss: 51 new functions, all
  identical): the stages played no longer called the targeted functions (`docs/en/plan_capture.md`,
  "End of the captures"). The bench now measures the **coverage** of the original (`difftest2.py --cov`, `suite.py --cov`: share
  of its instructions executed over the draws carried out without a fault). Result: 355 functions never captured and poorly covered
  (unverified or < 50%), listed in `build/a_verifier.tsv`.
- **Graft on a real state** (`tools/graft.py`, index of snapshots per level `tools/snapindex.py` →
  `build/snapindex.tsv`): calls any function on the memory of a snapshot taken in game, original
  then C. Options:
  - arguments set (`--set`), multiple cases (`--setup`);
  - stubs (`--stub NOM[=VAL]`, `--auto-stub`: the game function that makes a kernel call, like the sound lock);
  - cumulative coverage (`--covout`).
- **Wave 10** (5 agents, verification and not writing):
  - the 355 functions are verified on real states, most at 90–100% of the original. For the functions
    that the game data never uses, the agent constructs the state: AI trees, shooter camera, LNK links,
    lights…
  - **12 inverted conditions fixed**, which neither the random bench nor the captures had seen:
    - `fn_vSetCustombitSubAnim`;
    - `LNK_fn_p_DoBehaviour` (2);
    - `fn_p_stWorldMapProc`;
    - `SAI_fn_bInsertAnElementInList`;
    - `INO_fn_hConnectThisDevice` (2);
    - `MEC_fn_EdgeAnalysisForCliff`;
    - `MEC_fn_vClimbObstacleManagement` (3);
    - `MEC_fn_vGiObstacleManagement`.
  - Object initialization constants renamed according to usage: 4 = death of the player, 5 = "always" object created.
  - Suite: 2,804 identical, 3 failing (known), 536 unverified at the random bench, partly covered by the grafts.

- **Native skeleton and wave 11, 2026-12-09**:
  - `tools/native/build.sh` compiles all of `src/` for arm64 and classifies the missing symbols
    (`docs/en/portage_natif.md`, "Native skeleton").
  - Globals: typed definitions with their initial values, generated in `#ifdef R3_NATIVE` blocks at the end
    of the file (`tools/native/gen_globals.py --apply`). The bench does not see them.
  - Aliases for functions with the same code: `tools/native/gen_aliases.py`.
  - Wave 11 (5 agents): 79 logic functions never written, which `fundump.py` was discarding (they call the
    compiler's float save). All verified by graft.
  - Native link: 248 missing symbols instead of 1,552:
    - about 40 logic functions, about ten of which await the port's C++ classes (CString, CMacGame,
      CDisplayManager, CMemBuffer);
    - sound;
    - libpng and libjpeg;
    - 98 system imports.
  - Suite: 2,854 identical, 3 failing (known).

- **Wave 12, 2026-12-09** (4 agents): 36 logic functions written and verified by graft:
  - base collision and swimming; the grafts corrected 8 inverted conditions before delivery;
  - health bars, menus, GLI sprites, `AGO3_vAddPart`, `DrawToby`;
  - C++ methods of the game written in C (`C_WaterFx`, `C_FxList`);
  - JPEG loader with `setjmp`.

  Port layer started in `port/`: SDL for the window and input (decision). Native
  link: 229 missing symbols, namely 108 system imports, 53 sound functions, about 50 newly called AGO3 and
  C_WaterFx methods, 9 port layer functions and 6 globals. Suite: 2,877 identical,
  3 failing (known).

- **Wave 13 and port layer, 2026-12-09**:
  - Wave 13 (3 agents): 46 functions written, all verified by graft: `Init` methods, constructors and
    destructors of the AGO3 classes, `C_WaterFx`, `C_FireFx`, `C_GrassFx`, lists of the sprite generator. Only
    7 logic functions remain unwritten, including the demo, dead on Mac, and a `std::map`.
  - `port/`: abstract system layer (`port/sys/r3_sys.h`, POSIX backend). On top of it:
    - Win32 threads and synchronization;
    - files and paths;
    - `.ini` files;
    - C++ classes of the Mac port in C;
    - imports read through the TOC (`R3_IMP_<nom>`).
  - Native link: 117 missing symbols. These are mostly the window and input (SDL), sound
    (usnd interface) and video.
  - Suite: 2,916 identical, 3 failing (known).

- **Native executable, 2026-12-09**: the native link succeeds (arm64, 0 missing symbols).
  - Wave 14: last functions of the game, including display initialization (creation of Direct3D), the cursor and
    video playback; `ColourFontDXTexture` and `fn_vEmptyFunction2`.
  - `port/` (everything behind abstract interfaces):
    - POSIX system layer;
    - files and paths;
    - `.ini`;
    - SDL3 window and input (Win32, DirectInput 8);
    - emulation of Direct3D 8 on a rendering layer, null backend;
    - sound: usnd interface and null backend, catalog in `docs/en/son_usnd.md`;
    - C++ classes of the Mac port in C (CString, CMacGame, CFile, CMemBuffer…).
  - Not yet executed at that date: level loading in 64 bits remained to be written (done since: "Native
    loader", below).
  - Suite: 2,926 identical, 3 failing (known).
- **64-bit pass and startup, 2026-12-09**:
  - Wave 15 (5 agents): 237 → 6 64-bit problems, identical PowerPC assembly for all functions
    (`tools/native/asmdiff.py`, safeguard of each porting pass).
  - Wave 16: `WinMain`, creation of the main window, `fn_v_EngMain_MainInit` (the real startup, called by
    the port's `main`). The native executable starts, creates Direct3D (emulated) and stops at the loading of the fix.
- **Native loader, 2026-12-09 and 10** (`docs/en/portage_natif.md`, `tools/loader/`):
  - study: level data almost all used in place, hybrid strategy (bulk left in the buffer,
    structures with pointers copied into native layout);
  - waves 17 and 18 (7 agents): type schema of 123 zones, 99.996% of the 1.8 million relocated pointers
    typed, no instance rejected; 64-bit truncations fixed (design variables, sound events);
    reference translator `translate.py` (fix and intro_15 to arm64, self-check without error);
  - port: host libjpeg, real display modes (SDL3), STR# 1004 texts of the application.
  - Suite: 2,929 identical, 3 failing, all explained:
    - `MEC_fn_vDynamicComputeAbsoluteMatrix`: uninitialized memory in the original (`MAT_fn_vCompose`, type
      drawn at random by the bench; `docs/en/bugs_originaux.md`);
    - `GLI_xAdjustCameraToViewport2`: undefined r3 left by `sqrt`, passed on by the caller;
    - `AGO_vCreateFootStep`: limit of the bench. CodeWarrior passes the 16-byte vector by value in r5 to r8; the
      bench's clang build passes a pointer to a copy, and the bench draws an integer for this parameter.

Other tools: `tools/disas.py MOTIF` (annotated disassembly), `tools/leafdump.py MODULES` (leaves grouped
by identical code), `tools/survey.py` (calls and globals of each function), `tools/reach.py` (reachable
functions: 6,782 out of 6,782 in `build/functions.tsv` as of 2026-12-12; 6,234 out of 6,240 before the reconstruction
of the bounds by `tools/tb_names.py`), `tools/funcindex.py`, `tools/ppcdis.py` (llvm-mc disassembly, cached:
capstone does not know `fcmpo` and other instructions).

Address mapping: IDA code section = offset in the code section; IDA data = offset
+ 0x2c5350; TOC (r2) = data + 0x8000 (some variables are stored in the TOC zone itself).

## Status

- 2026-12-04: environment complete. **Rayman 3 1.0.2 runs in rppc, with sound and videos**: intro videos,
  title screen, menu ("1.0.2"), name entry, first level. Screenshots in `docs/`.
  Driving it: `rsession.py start`, `launch "/Applications/Rayman 3/Rayman 3"`, (first launch: click on "No"
  (607, 323) in the update dialog), `keydown 53`/`keyup 53` (Escape) at the title screen, Enter (`36 13`),
  arrows (125 = down). Keys must be held (~250 ms): the game polls the keyboard state.
- 2026-12-04: differential bench under Unicorn in service; **MTH: 12 functions identical to the bit**
  (3,000 cases each). Also compiles for ARM64 and x86-64. Remaining in MTH: `MTH_fn_vInit`, the two
  rotation functions (they call `sin`/`cos`/`sqrt`/`acos`: a decision on the math library will be
  needed to stay exact from one platform to another), and three duplicate copies (`_0`).
- 2026-12-04: leaves of the engine modules (MTH, HIE, GEO, COL, SECT, WP, CAM, MAT, MEC, PLA, GMT, GLI, TEX,
  IPT, INO, INT, ISI, GAM, CS, PCS, MC), four agents in parallel for part of them; first functions with
  globals and calls (HIE matrix stack, GEO far plane, GAM loading state). Full suite
  (`difftest2.py -n 500`): **352 original functions identical to the bit, 0 failing**, 3 skipped (undecorated
  names: `MAT_fn_bHasScale`, `MAT_fn_p_stGetTranslation_Handle`, `MAT_fn_vSetTranslation`).
  Log: `build/suite.log`; progress: `tools/status.py`.
- 2026-12-04, wave 2 (functions with calls and globals of the prefixed modules, without imports or indirect calls;
  five agents and their sub-batches): full suite (`tools/suite.py -n 200`), see `build/suite/bilan.txt`.
  Result (with `-fwrapv` and the corrected bench): **979 original functions identical to the bit, 0 failing,
  142 unverified** (no draw without a fault in the original: realistic global state to be supplied).
- To tidy up: code grouped into a single .c by the agents to work around a bench defect fixed since
  (col.c, cam.c, gli.c, hie.c, mec.c, geo.c, fil_list.h).
- 2026-12-04: bench on real states (captures in the save's level): **65 functions captured, 65
  identical on a real state**. Two real translation errors found and fixed, which the random bench let
  through: two inverted conditions (`bf eq` read backwards) in `HIE_fn_vSendCharacterToViewport` (dynamic
  shadow: choice according to the result of the clipping) and `HIE_fn_SendListOfFakeInstanceToViewport` (flag +0x540 set
  if the global at 0x1f89e0 is zero). The other differences came from the bench (Unicorn calls the interrupt hook
  with the PC already advanced: OpenGL gateway read one entry too far; output buffers of glGet*; stack leftovers).
- Next steps: capture ALL the recompiled functions in game (inverted conditions pass the random
  bench); capture the functions not yet called (sound, cinematics…); indirect calls
  (CFM function pointers: transition vectors); remaining imports (sprintf…, Toolbox, IndirectX); unnamed
  functions (sub_…) that are called; usnd sound module (C++); functions without a prefix (AI: `fn_p_st…`, ~2,900).
- 2026-12-04, in-game captures of all the recompiled functions (1,124 addresses; `$R3ENV/snap`: game
  played, first level and level change; `snap_r2`: launch; `snap_r3`: menus, game and exit by
  script): **768 functions captured, 738 identical on a real state**, 5 differences specific to the bench (stack bytes
  never initialized copied by the original into an object: `SND_fn_lCreateMicroSound`, `SND_fn_vSetRetMicroSound`,
  `SND_fn_s32AddVolumeLineSound`, `GAM_fn_vReadUbiIniFileForGame` via `sscanf` on an empty string; undefined f1 of
  `GLI_xSetMaterialTextureScrollingOnOff`), 24 unverified (original faulting: initializations and shutdowns),
  1 skipped (`MAT_fn_vSetTranslation`). Six real errors fixed: `CINE_fn_bIsCinePlaying` (end of function taken
  for dead code), `CAM_fn_vConstraintMoveCutAngles` and `CAM_lHaveITakeSThgIntoTheMug` (inverted conditions),
  `GLI_DRV_vComputeFogEffect` and `GLI_vFogOff` (fog parameter pointers taken for versions),
  `GLI_vDoMaterialSelectionForSpriteGenerator` (chroma key bit inverted). Random suite unchanged: 979 identical,
  0 failing. Not captured (356): gamepad and force feedback, tools (lighting computation, debug camera,
  split screen, demo), commands called through pointers from the scripts, object creation of the text loading
  (the game loads its levels in binary). List: `build/snap_targets_rest2.txt`.
- 2026-12-04: calls through function pointers followed by both benches (`tools/icall.py`). First AI module
  (`src/ai`): tables of conditions, functions, procedures, operators, and the interpreter's dispatch
  (`fn_p_stEvalTree`, `fn_p_stEvalCondition/Operator/Function/Procedure`); types `tdstNodeInterpret` and
  `tdstGetSetParam` moved from cam.h. Random suite: **988 identical, 0 failing, 142 unverified**; replay
  of the captures unchanged (the CAM functions that call `fn_p_stEvalTree` now go through the recompiled
  version and its indirect calls: identical). System call (`sc`) still treated as a fault: simulating
  it (mach_msg, write) makes the libraries loop. Remaining without a prefix (mostly AI, excluding libpng/libjpeg):
  1,434 testable groups (`fundump.py --indirect -`).
- 2026-12-07, wave 3 (AI, four agents in parallel, one folder each: `src/ai_fn1` conditions/functions/
  procedures, `src/ai_fn2` procedures/operators/fields, `src/ai_interp` interpreter core, lists,
  design variables, shooter camera, `src/ai_engine` engine side: collision sets, zones, objects,
  states, pause, scores, 2D menu, teleportations): ~980 more functions. Full suite: **1,879 original
  functions identical to the bit, 0 failing, 265 unverified** (to be captured in game). Bench: r3 not compared for
  a function without a Hungarian prefix declared void in C; jump tables and code pointer tables never drawn at
  random; stack address copied on both sides tolerated. Large pieces remain (`fn_p_stAffectOperator`,
  `fn_vEngine`, computation of animation frames, 2D menu, AI collisions, Mario/Back cameras) as do the functions
  that call unnamed code or C++ methods.
- 2026-12-07, in-game captures of wave 3 (`snap_r4`: launch, menus; `snap_r5`: save D, loading,
  death of Rayman, ~10 min of scripted movement): **522 more functions captured, 495 identical on a real
  state**, 3 differences specific to the bench (non-recompiled original code that reads a stack zone never filled:
  `SND_fn_lCreateMicroSound` via `fn_vAddMicro`/`fn_vMicroInit`, and the display rate requested from the driver by a
  native call not executed in `GLI_DRV_vFlipDeviceWithSyncro` via `fn_v_EngMain_GlobalInitAfterCreateFrame`),
  14 unverified (that day's record does not detail the other 10). Capture stopped for lack of space: the Crucial_X8 disk is full (the `r3env` image can no longer
  grow). ~890 targets never reached remain (`build/snap_targets_ai2.txt` minus `snap_r5`).
- 2026-12-07: types defined twice merged (one definition per structure, see "Structures": `gam_object.h`,
  `gam_engine_struct.h`, `ai.h`, `*_types.h` of CS, CAM, DNM, WP; `GLD_tdstViewportAttributes`, `GEO_tdstColor`,
  `tdstCheapCharacterList`); a single name for g_stEngineStructure (`GAM_g_stEngineStructure`) and for a few
  other addresses with two names. No machine code change (disassembly of all the objects compared before and
  after). Suite: 1,879 identical, 0 failing, 265 unverified; captures unchanged (snap 645/2/18, snap_r2
  74/3/3, snap_r3 19/0/3, snap_r4 361/3/12, snap_r5 134/0/2). Remaining aliases: `GAM_g_ulDetailsValue` (first
  field of `GAM_g_stOptions`), `Mmg_`/`MMG_g_a_p_stBlockInfo…` and `GAM_g_stMicroList`/`GAM_g_p_stMicroInfo`
  (different interpretations, not settled).
- 2026-12-07/08, wave 4 (four batches in parallel: `jeu` — PLD, RND, MNC, GAM loading, SAV2, FIL, VID, TXT,
  TFMT, IPT, INO, AGO, engine side of the characters; `moteur` — MAT, CAM, GMT, DNM, MEC, MTH, WP, COL, INT, small
  modules; `ia1` — interpreter and remaining procedures of the AI; `affichage` — GLI, GLD, GLIDX8, TEX, GEO, VIG, HEA,
  WAT, SHW, PIC, LUM, M2D), with the calls to the system libraries. The session crashed at the end of the wave (system
  disk at 240 MB, swap full, cause external to the project); resumed on 2026-12-08. Bench revised (see
  "Benches"): results of the import handlers finally returned (`li r3,0` overwrote them), return type according to
  the C when it contradicts the name, fault of the original alone = undecidable, strings compared by their text, stack and
  **all registers** reset to zero at each execution (r11-r31, floats, CR, CTR, XER, FPSCR leaked from one
  draw to the next), fingerprint cache, parallelism, reserve of random words, abandonment of functions that
  loop (50 draws) and a budget of 120 s per copy, memory safeguards. Full suite in 7 min 40 s without cache.
  Real differences fixed: `GEO_fn_vAddObjectToSphere` (list of points read once before the loop),
  `IPT_fn_vResetInputEntry` (callback condition inverted: `bf eq`), `RND_fn_lGetLongRandomValue` (table
  size reread after the index is written), `fn_p_stCode4LitCentreZDx`/`DimensionZDx` (`stArg` read uninitialized
  by `fn_p_stEvalTree`). Suite: **2,248 original functions identical, 0 failing, 349 unverified** (including 14
  stopped by the budget, 3 that loop). Remaining to do according to the agents' reports: ~200 groups of batch
  `jeu`, ~70 of batch `moteur`; skipped functions (C++ methods, unnamed code: `build/functions.tsv` does not name
  0x15bbc0 `Mmg_fn_v_SetModeAlloc`, 0x170470, 0x1705b0, which block about thirty groups including HMU).
- 2026-12-08, wave 5 (five batches in parallel on the rebuilt function table: `ia` — remaining operators, functions
  and procedures of the interpreter; `jeu` — design variables, sound objects, 2D menu (selection,
  options), allocation, demos; `moteur` — CAM, MEC (walls, ground, cliffs), COL, DNM (camera); `affichage` — AGO2
  (particles), creators `CreateType…AGO`, AGO3, GLI, ISI, LNK, new folder `fx` (water, fire, grass);
  `systeme` — new modules `mmg` (memory blocks) and `erm` (errors), HMU (malloc/free/realloc), IPT
  keywords, INO force feedback, GAM multi-screen, SAV2, FIL, AI batch processing): ~400 groups. Suite:
  **2,579 original functions identical, 1 failing, 409 unverified** (full suite in 171 s, cache included).
  Merge: `AI_g_ucExecuteVariableFlag` (0x24beb8) renamed `GAM_g_szRootDirectory` (it is the root directory,
  prefix of all the paths "%s\\%s"); duplicate `EngMain_g_stMainInfo` removed. Open failure:
  `MEC_fn_vDynamicComputeAbsoluteMatrix` (2 cases out of 200: a word is 0 in the original and a stack address
  in the recompiled version, copied by a Python handler from the stack; zeroing the local matrix
  changes nothing; cause not established then, established later: uninitialized memory in the original,
  `MAT_fn_vCompose` with a type drawn at random by the bench, `docs/en/bugs_originaux.md`). Lessons from the agents: the random bench lets through inverted
  conditions on rare values (types 7/8, mouse available) — three batches found and fixed some; in-game
  captures a priority for IPT, INO, MEC, AGO. Bench limits observed: `GlobalAlloc` returns 0 (Mmg only tested
  on its error path), structures passed by value not handled by the stubs. Leftovers: shooter cameras
  (the `CAM_Shooter` structure must move to a header), large pieces of the AI (`fn_p_st3DProc`, Mario joystick,
  texts, credits), game loop and most of the 2D menu, animations, WAT/SHW, GLI drawing, INO/FIL/TFMT/TXT, all of SND
  (C++ methods).
- 2026-12-08, in-game captures (game played in the window, several levels; targets: the 1,791 copies never
  verified on a real state): `snap_v6` (715 snapshots) then, after another "dead keyboard" in windowed mode,
  `snap_v6b` (525, remaining targets): **670 functions captured, 560 identical on a real state**. Real differences
  found and fixed: `GLI_xCreateMaterial` (diffuse written to G, B, A instead of R, G, B: one field too far),
  four DX8 buffer creations (`GLI_lpCreate…ForShadowVol`, `…ForSpriteGenQuads`, rain: condition
  `IsTnLHardware` inverted, `bf eq`). Replay of `snap_r2`: `GEO_fn_vInitBoundingVolumeMaterial` repaired by the same
  fix. Differences specific to the bench: copies of never-initialized stack by the original code (SND microphones,
  `GAM_fn_vReadUbiIniFileForGame`, `GLI_fn_vSetAdapterIdentifierByName` after a failing `sscanf`,
  `fn_v_EngMain_GlobalInitAfterCreateFrame`), undefined f1 of `GLI_xSetMaterialTextureScrollingOnOff`, and
  **calls through the method table to the port's Direct3D emulation library with a real** (the stencil
  of `glClearStencil` misplaced: `GLI_DRV_vClearDevice`, `GLI_ClearZBufferRegion`, `GLI_fn_vClearStencilBuffer`; the
  stub does not know the signature outside the fragment; will disappear with the rendering abstraction layer). Settled afterwards by
  a trace of the writes (`R3_TRACE_ADDR=adresse` or `début:fin` for `snaptest.py`: each write that touches the
  zone, with pc and lr, in the original execution then the recompiled one): two more inverted conditions (`bf eq`
  after `clrlwi.` or `cmplwi 0`), which the random bench passed: `fn_vReinitAnimsStackSizes` (the original writes 0
  only into sizes that are already zero: without effect, reproduced, "sic") and `fn_vInitObjectsWhenPlayerChangeSector`
  (reinitializes the sectors that are NOT in the activity list of the new sector). Bench: an unresolved import in a snapshot no longer crashes the
  replay; a function with the "x" prefix declared `void` in C no longer has its f1 compared.
- 2026-12-08, wave 6 (five batches: `cameras` — initializations of the shooter cameras and their procedures, visibility,
  speeds, camera obstacle; `moteur` — waypoint graphs, static COL, GEO, IPO, MTH, SECT/SCT, MOR; `ia` —
  `fn_p_st3DProc`, credits, save, texts, SPO aiming; `jeu` — animation interpolation, static allocation,
  "always" characters, 2D menu animations, main loop; `affsys` — INO devices, FIL, GLI 2D drawing and
  fog, TFMT, SHW, SAV2, GLD): ~140 groups. Before: `CAM_Shooter` structure moved into
  `src/ai_interp/cam_shooter.h`. Suite: **2,669 original functions identical, 2 failing, 448 unverified**
  (failures: `MEC_fn_vDynamicComputeAbsoluteMatrix`, open, explained since by `MAT_fn_vCompose`; `GLI_xAdjustCameraToViewport2`, undefined r3 left
  by a library `sqrt`, passed on by its callers: undecidable). Replay of all the captures: one new
  difference on a real state, **`COL_fn_vAddInStaticCollisionTable`** (wave 6, seen via `CAM_lHaveITakeSThgIntoTheMug` in
  `snap`): four obstacles inserted on both sides, but the original shifts the table for three of them and the
  recompiled version appends them at the end; constants, offsets and addresses verified identical; settled afterwards: inverted
  condition (`bf eq` after `cmplw`: the shift is reduced by one only if the addresses are EQUAL, a safeguard against
  overflow of the static table), taken by the agent for a bug of the original. Same misclassification for
  `fn_p_st3DProc` (procedure 172: the rest is done only if the channel's superobject is NOT null; a second inverted test,
  designated perso ≠ perso of the ultra-operator, found later by the moor_60 capture). Both entries
  are removed from `docs/en/bugs_originaux.md`. Bugs of the original from this wave added to
  `docs/en/bugs_originaux.md` (24 entries). Leftovers: shooter camera modes (`fn_MarioMode`, `fn_BackMode`,
  `fn_StrafeLockMode`), large MEC (ground/climbing obstacles, base mechanics), Mario joystick, `fn_vEngine` (view
  `CINE_tdstCineList_` to be settled), GLI drawing (texture selection, DX8 buffers, shadows, world sprites), WAT,
  AGO, texts, 2D menu (page drawing), demos. To target in captures: all the GLI drawing and the functions of the wave
  (none has a snapshot yet).
- 2026-12-08, independent audit of `docs/en/bugs_originaux.md` (one agent, each entry reread in the assembly before
  its description): 46 entries, 2 false (`DEMO_fn_vLoadFromFile`: Cancel quits the game, no endless loop;
  `fn_iAppendKey`: reads exactly (bits + 7) / 8 bytes), 1 more inverted condition of the C taken for a bug
  (`TFMT_pszReadNextChar`, fixed; the bench did not distinguish the two versions), 7 descriptions made more precise, the
  others confirmed by their branch. `IPT_g_a_stJoyButtonCodes`: 76 entries (and not 44). `snaptest.py`
  accepts `--json /dev/null`.
- 2026-12-08, batch `sav` (one agent): disk functions of the SAV2 module written (`SAV2_fn_bReadAllFromDisk`,
  `SAV2_fn_bReadHeaderFromDisk`, `SAV2_fn_bSaveAllOnDisk`, `SAV2_fn_bRemoveSaveFromDisk`, `fn_vMyFinishWrite`):
  identical at the bench (paths without a file only: `fopen` returns 0 at the bench; `fn_vMyFinishWrite` verified on
  random buffers), and verified outside the bench by a native build with a test port layer:
  reading then rewriting the player's five saves and a synthetic file (all field types,
  runs of more than 127 bytes) identical to the byte. `CByteSwap` (ZonicLib) disassembled: the Mac port keeps
  the PC's little-endian format, except for vectors and names of 2 or 4 bytes. Header `SAV2_tdstHeader` named
  after the port's template. Format: [`docs/en/format_sauvegarde.md`](format_sauvegarde.md); tool
  `tools/savetool.py` (exact round trip on the five saves).
- 2026-12-08, in-game trial of a save generated by `tools/savetool.py` (copy of K with `szLevelName` =
  "Moor_00" and `MaxIndCurrentEnv` = 4, stored under a new name then removed): the game lists it, loads it and
  starts in Moor_00 (4th world). The bits of `global save` (powers, events) remain to be identified for a fully
  consistent state. Suite: 2,674 identical, 2 failing, 448 unverified.
- Later summaries: in "Benches" above, by wave. Last full suite (waves 17 and 18, 2026-12-10):
  2,929 identical, 3 failing, all explained. Since then, waves 21 and 22 and the native port's fixes
  have been verified function by function (`tools/difftest2.py`), without a new full suite. The state of the native
  port (Vulkan rendering, SDL3 sound, videos; first worlds played, but bosses, bonus levels and worlds after Wood_11 not
  yet tried) is in `docs/en/portage_natif.md`.
