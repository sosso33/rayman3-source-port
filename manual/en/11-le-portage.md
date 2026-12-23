# 11. The port

*[Version française](../11-le-portage.md)*

← [Contents](README.md) · previous: [Input, options and window](10-entrees-options-fenetre.md) · next: [The evidence](12-les-preuves.md)

---

## In short

The native port runs the reference code, the code that was verified against the original, on a current 64-bit machine. It
rests on a simple rule: **one abstract interface per service, and one backend per platform**. Threads and time, window
and input, rendering, sound and videos each have their interface; only the corresponding backend talks to a system
library. Today, the backends are POSIX, SDL3, Vulkan and FFmpeg on computers, those of the PS Vita, and "empty" backends
for tests.

Above these interfaces, the port **imitates what the game believes it has around it**: Windows (windows, threads, files,
settings), DirectInput 8, Direct3D 8, Ubisoft's sound engine and the C++ classes of the Mac port. The game thus keeps its
own startup, display and input code, unchanged.

The move to 64 bits was the largest part of the work. The original's code assumes everywhere that a pointer fits in 4
bytes: in the level data, in the AI nodes, in hard-coded sizes, in partial views of structures. The project fixed these
places without ever changing the PowerPC machine code that the bench's compiler produces from them, so that the
verifications made against the original remain valid. Then it played, and fixed one by one the defects that appeared only
in game.

The result, at the date of this snapshot, is a macOS executable for Apple processors that starts, plays the movies, goes
from the menu to the first levels, saves and reloads, holds 60 frames per second in 4K, and occupies 245 to 284 MB of
memory in 1024 × 768 depending on the measurement. The rest of the game has been verified only by loading levels, with
Rayman standing still.

The same rule was put to the test by a second machine, the **PS Vita**: a handheld console with a 32-bit processor, no
keyboard and no window, with its own graphics library. Its backends had to be written, and only a few fixes had to be
made to the game. It runs there with sound and movies; most of the work then went into speed.

## In detail

### The rule

It is written at the top of each interface:

| interface | backends | choice at build time | what the header says |
|---|---|---|---|
| `port/sys/r3_sys.h` | `posix`, `vita`, `win32` | `R3_SYS` | threads, locks, conditions, waiting, time, files; "the rest of the port NEVER calls pthreads" |
| `port/host/r3_host.h` | `sdl3`, `vita` | `R3_HOST` | window and input; nothing other than the backend calls SDL |
| `port/render/r3_render.h` | `null`, `vulkan`, `gxm` | `R3_RENDER` | no code outside a backend calls a graphics API |
| `port/sound/r3_sound.h` | `null`, `sdl3` | `R3_SOUND` | no code outside a backend calls an audio API |
| `port/video/r3_video.h` | `null`, `ffmpeg`, `avplayer` | `R3_VIDEO` | no code outside a backend calls a decoding library |

The common parts reusable by another backend are in standard C only: `port/sound/common/`, `port/video/common/`,
`port/render/common/` (zlib for the PNG files of the captures, effect passes, render thread) and the loader
`port/loader/`.

The rule is not only aesthetic: the default rendering backend went from null to Vulkan without touching the game, and the
Vita port required only new backends and a few fixes. Sound is built with the SDL3 backend, the default in
`tools/native/build.sh` since 2026-12-23, or null. Both keep the same contract, and `tools/native/run.sh` puts SDL on the
"dummy" audio driver by default so as not to play anything on the speakers without being asked
(`docs/en/portage_natif.md`, "SDL3 sound connected").

### The layers

```mermaid
flowchart TD
    G[reference code src/ compiled in 64 bits] --> C[glue port/glue/ : compiled with the game's headers]
    G --> W[Win32 emulation : port/win32_*.c, port/r3_path.c]
    G --> X[C++ classes of the Mac port in C : port/cpp_classes.c, port/cpp_files.c]
    C --> D3D[fake Direct3D 8 : d3d8.c] --> R[r3_render.h] --> RV[vulkan or gxm]
    C --> SND[usnd as seen by the game : snd.c] --> S[r3_sound.h] --> SS[sdl3]
    C --> Z[zones : r3_zones.c] --> L[port/loader/]
    W --> DI[DirectInput 8 : dinput8.c] --> H[r3_host.h] --> HS[sdl3 or vita]
    W --> SY[r3_sys.h] --> SP[posix or vita]
    X --> V[r3_video.h] --> VF[ffmpeg or avplayer]
```

* **The glue** (`port/glue/`) is compiled like `src/`, with the game's headers, under `R3_NATIVE`: it can read the game's
  structures. It carries the startup (`r3_glue.c`), the fake Direct3D (`d3d8.c`), usnd as seen by the game (`snd.c`), the
  loader's zones (`r3_zones.c`), accessors written with their true type (`r3_accessors.c`), the replacement textures
  (`r3_texpack.c`), the Xbox grading (`r3_xbox_grading.c`) and the debugging traces.
* **The Win32 emulation** (`port/win32_sync.c`, `win32_files.c`, `win32_window.c`, `win32_config.c`, `r3_path.c`) and
  DirectInput (`port/dinput8.c`) do not see the game's structures and call only the interfaces.
* **The C++ classes of the Mac port** rewritten in C: `CString` (`std::wstring` representation), `CMacGame` (a method
  table of which the game calls only two entries), `CFile`, `CMacFilePath`, `CQuickTimeUtilities::PlayMovie`,
  `CMemBuffer`, MacDoze and Toolbox services (`port/cpp_classes.c`, `port/cpp_files.c`).
* **The services** `R3_…` (`port/r3_services.c`): `new`/`delete` operators, `R3_MemMove`, `CByteSwap` (nothing to do on a
  little-endian host with little-endian files), `R3_Unlink`, and **`rand`/`srand` from the MSL library** (linear
  generator, seed 1): the game depends on the exact sequence, and the host's C library must not supply them
  (`docs/en/portage_natif.md`, "Already written").
* **The image libraries**: the game is linked to the real libpng and the real libjpeg. `png_check_sig` no longer exists
  (use `png_sig_cmp`); the game calls `jpeg_CreateCompress` with the original's 32-bit structure size, hence a relay; the
  source and destination on a game file are in `port/glue/jpeg.c` (same document).

In the native port, `src/platform/r3_port.h` renames the game's file functions to `R3_fopen`…: the host's C library stays
intact for libpng and the others. The decorated names of the C++ classes are used only by the bench; in the native port,
`port/` defines the readable name (same document).

### From the skeleton to the executable

The progression, according to `docs/en/decompilation.md` and `docs/en/portage_natif.md` ("Native skeleton"):

| date | step | symbols missing at link time |
|---|---|---|
| 2026-12-09 | skeleton: the 238 files of `src/` compile for arm64; 31 sizes frozen in 32 bits neutralized for the skeleton only | 1,552 |
| 2026-12-09 | wave 11: globals generated, 79 logic functions never written before | 248 |
| 2026-12-09 | wave 12: 36 functions, start of `port/` | 229 |
| 2026-12-09 | wave 13: system layer, files, `.ini`, C++ classes | 117 |
| 2026-12-09 | wave 14: last functions of the game, SDL3 window and input, emulated Direct3D 8, usnd | **0** |
| 2026-12-09 | wave 16: `WinMain`; the executable starts, creates Direct3D and stops at the loading of the fix | — |
| 2026-12-10 | waves 17 to 20: native loader connected, game loop | — |
| 2026-12-10 and 11 | Vulkan, SDL3 sound, first play sessions, videos | — |
| 2026-12-12 | the game also launches on a PC installation | — |
| 2026-12-13 | PS Vita: system layer, GXM rendering, host, sound, movies, first play sessions on the console | — |
| 2026-12-13 to 16 | render thread, data packs, optional Xbox effects (chapter 8) | — |
| 2026-12-23 | build from a fresh clone, `build.sh` and `run.sh` at the root | — |

The original's **globals** (1,218 were missing from the skeleton; only 214 have a non-zero initial value) are defined with
their initial values in `#ifdef R3_NATIVE` blocks at the end of files, generated by `tools/native/gen_globals.py`.
Functions with the same code are connected by aliases, whose list is tracked in `tools/native/aliases.txt` (produced by
`gen_aliases.py`), but false aliases appeared in the native port (same PowerPC code, different structures):
`gen_aliases.py` "will have to be limited to functions without memory access" (`docs/en/portage_natif.md`, "Wave 20").

### The 64-bit pass

**The inventory** (2026-12-08, over 95,000 lines of `src/`, `docs/en/portage_natif.md`, "Established"):

* byte order causes almost no problem for the code: it reads fields, not the bytes of a word;
* the layout: the 477 `R3_CHECK_OFFSET` hold on i386 and armv7; only the size of pointers changes the layout; in 64 bits,
  372 checks fail on 131 structures;
* 226 pointer ↔ integer conversions, 90% in the AI (chapter 4);
* about twenty hard-coded sizes and offsets;
* modulo 2³² arithmetic imitated for fidelity;
* the ABI: `long` (correct in LP64; 32 bits on Windows x64, where the last cases were fixed on 2026-12-23), plain `char`
  (the bench compiles for a target where it is unsigned, whereas on Apple arm64 and x86 it is signed), `libm` (results
  different from the MSL in the last bit), reads of the executable by the protection code, to be neutralized.

**The pass** (wave 15, 2026-12-09): 237 → 6 64-bit problems, **identical PowerPC assembly for the 3,612 functions**,
verified by `tools/native/asmdiff.py`; types `R3_uintptr_t` / `R3_intptr_t` (same code in 32 bits); memory managers with
a pointer-sized word; integer/pointer unions of the AI (`docs/en/decompilation.md`). `asmdiff` has since been the safeguard
of every porting pass.

**The defects found by playing** fall into a few families, all fixed "with PowerPC assembly unchanged"
(`docs/en/portage_natif.md`, "Wave 20" and "First games played"):

| family | examples (chapter) |
|---|---|
| partial views at 32-bit offsets | AI sector, far plane (5); list of cutscenes (2, 7); AGO3 objects (6); waypoint graph (4) |
| hard-coded sizes | copies of the blocks of the "always" objects (6); save element (3); allocation of a viewport (2) |
| globals too small | table of static obstacles (5); menu pages (7); level objects |
| two globals for one address | game options (10); microphones (not fixed) |
| 4-byte nulls in pointers | AI parameters (4) |
| comparisons with −1 | missing collision material (5) |
| arrays of 4-byte pointers | shortest path in graphs (5) |
| incomplete method tables | AGO3, fire (6) |
| 32-bit integers carrying pointers | sound events, sound objects (9) |

Added to these are **real decompilation errors**, also present in 32 bits, that only the game revealed (chapter 4), and
which did change the assembly of the corrected function.

### The build

`./build.sh` at the root checks the dependencies then calls `tools/native/build.sh` (macOS) or, with `vita`,
`tools/native/build_vita.sh`; `./run.sh` launches the game on a data folder. The files are compiled in parallel (`JOBS`),
and nothing other than the repository and the packages is needed (headers of these scripts).

`tools/native/build.sh` compiles in `-O2` by default (`R3_OPT=-O0` for debugging), with safeguards for decompiled code:
`-fno-strict-aliasing` (views and words reread under other types), `-fwrapv` (signed overflow as on PowerPC),
`-fno-delete-null-pointer-checks`, `-ffp-contract=off` (the original's FMAs are explicit) (same script;
`docs/en/portage_natif.md`). These are the rules of the reference code, valid for all compilers (`docs/en/decompilation.md`,
"Recompiled code").

An ordinary build never modifies `src/`. Regenerating the aliases and the missing globals requires the original
executable and is done on request, with `R3_REGEN=1`; before 2026-12-23, a link failure was enough to trigger it, and
could empty generated blocks (`docs/en/portage_natif.md`, "Tool").

### The PS Vita port

`docs/en/portage_natif.md` ("Vita port", "The game on Vita"); rendering is in chapter 8, controls in
chapter 10, sound in chapter 9.

**What 32 bits simplified, and what it hid.** On ARMv7, pointers have the size of the original's: the 279 files of `src/`
compile with all the size checks active. But "same layout" had been taken for "nothing to translate": structures were
read in place with the file's pointers (null menu texts, list of families traversed with an absurd type). The bench of
the 62 zones did not see it, since its reference had the same hole. On 32 bits, any structure that contains a pointer is
now copied and translated, and the remaining relocated words receive their address.

**The backends.**

* **system** (`port/sys/vita/`): threads and locks of the console's kernel, files with a 64 KB read buffer. The same bench
  of 77 checks (`tools/native/systest.c`) passes without a failure on macOS and under the Vita3K emulator; along the way
  it found a defect in the POSIX backend;
* **movies** (`port/video/avplayer/`): the console's hardware decoder, with movies converted in advance to H.264 Baseline
  and a separate Ogg sound track (`tools/video/convert_films.sh`); the graphics processor reads the picture in place;
* **memory**: 192 MB heap, with the console's extended memory mode, without which the graphics library did not start.

**A code defect revealed by another compiler.** A list declared with a single element, but longer in reality, was
traversed in full by Clang and reduced to its first element by GCC: at level change, the camera was destroyed. Real size
restored, and the optimization in question turned off for the whole Vita build.

**The emulator does not replace the console.** Vita3K was used for almost everything, but it does not limit memory, does
not read the picture back, and tolerates accesses and movies that the console refuses: the insufficient memory at
startup, the movies that did not start and the freezes caused by the log appeared only on the real machine.

**Speed.** At the Wood_10 bench (`R3_BENCH` replays the same passage), median frame on the console
(`docs/en/portage_natif.md`, "Smoothness on Vita, first pass" and "render thread"):

| step | ms per frame |
|---|---|
| `-O2` build | 23.81 |
| `-O3` | 23.45 |
| render thread | 18.81 |
| inline `fmaf` and `sqrt` (test15) | 17.7 |
| sound: data of finished voices cleared once (test18) | 16.4 |

The next-to-last line comes from the PowerPC's 1,978 "multiply then add" operations, which the console's processor does
not have: each one was a library call. The same computation is done inline, identically. A regression of the buffer
cache, found along the way then fixed, is told in chapter 8.

**The data.** `tools/pack/r3pack.py --profil=vita` prepares a complete folder: levels in the console's byte order,
converted movies, Xbox settings (`docs/en/pack_vita.md`).

### The data packs

A pack is a data folder assembled by `tools/pack/r3pack.py` from the user's copies (Mac, PC, 2003 Xbox, HD version,
textures from a mod), never added to the repository (`docs/en/packs.md`). Its profiles: faithful, restored (settings, movies
and finer textures from the Xbox), remaster (HD textures and movies first), vita. It can convert the levels from one byte
order to the other, with three checks: the 59 levels of the Vita pack pass them without an error (`docs/en/pack_vita.md`).

The level set of the HD version can also be converted (59 levels, reread without an error), but remains **experimental**:
unreadable texts, character shadows missing. `docs/en/hd_niveaux.md` concludes that the gain is small, since 92% of the AI
behaviors are identical and collision and geometry change clearly in only five levels, and recommends not investing in it
for now.

### Memory

Physical footprint in Wood_10, 1024 × 768: **446 → 245 MB** (`docs/en/portage_natif.md`, "Memory", 2026-12-11). The Mac
configurations recommended 128 to 256 MB of main memory and 16 MB of video memory.

Breakdown afterwards: 89 MB of images and private GPU memory, 46 MB of memory shared with the GPU (of which 38 MB of
rings), 98 MB of `malloc` (game, loader, texture copies), the rest in code and data of the libraries. Other levels:
Knaar_70 224 MB, Intro_15 238 MB, Sea_10 273 MB. On the game side, the engine's blocks keep the original's sizes (18 MB
binary block, temporaries of the fix and the level…), and the zones translated to 64 bits weigh about 28 MB; sound weighs
almost nothing (streamed reading).

**Measuring**: the macOS allocator returns freed pages when it wants; depending on the moment, the same measurement gives
245 or 320 MB in Wood_10. The game's share is read from the live memory (`vmmap --summary`, ALLOCATED column); the GPU's
share is stable.

**Second pass** (2026-12-13, with the profiler; `docs/en/portage_natif.md`, "Memory, second pass"): 284 MB in
1024 × 768 and 331 to 335 MB in 3024 × 1964, after halving the GPU rings and creating the copies of the frame on demand.
About 52 MB are a fixed cost of MoltenVK and the Metal driver. No leak over two minutes. These 284 MB cannot be compared
with the 245 of the first pass: the measurement varies from 245 to 320 MB depending on the moment.

**The Vita's budget**, measured on macOS with its settings, on seven levels: at most 124 MB of heap during a load and
55 MB on the GPU side, for about 365 MB of main memory and 128 MB of video memory ("Memory budget for the Vita").

Remaining leads: the engine's blocks reserve 36.4 MB and use 15 to 17.5 of them; only touched pages count on macOS, so
reducing them would gain only address space. The small blocks (45 MB) remain to be looked at; the extra cost of the
64-bit data has not been measured.

### Performance, in a word

The processor stays under about 1.3 ms per frame on an M3; the cost is on the GPU and has been divided several times over
by the specialization of the shaders (chapter 8). On the Vita, it is the opposite: the processor is the limit. For other
modest machines (mobile GPUs, Raspberry Pi 5), the document proposes internal rendering at a reduced resolution and
compressed textures (`docs/en/portage_natif.md`, "Optimization leads"); they have not been tried.

**The profiler** (`port/r3_prof.c`, `R3_PROF=FICHIER.csv`) measures each frame by zones (engine, AI, display, sound…) and
the memory, and writes a summary. Its measuring points in `src/` are empty outside the native port: PowerPC assembly
unchanged. It is what showed that macOS sleeps that were too long held the game at 54 frames per second instead of 60,
fixed since (same document, "Built-in profiler").

### The platforms

Built and played: **macOS on Apple processors (arm64)** and **PS Vita (ARMv7)**. The loader's tables are generated for
arm64, x86_64 and ARMv7 (`port/loader/r3_loader_tables_*.c`); the x86_64 build for macOS has not been tried (header of
`tools/native/build.sh`); `tools/check64.py` compiles `src/` for x86_64, arm64 and i386 (`docs/en/decompilation.md`). The
POSIX backend also targets Linux and BSD (header of `port/sys/r3_sys.h`).

**Intel Mac** (x86_64) is experimental too: `./build.sh macos-intel`, with no change to the code. Tried under Rosetta
only; in Wood_10 and Intro_15, the same key sequence gives the same traces as on Apple Silicon
(`docs/en/portage_natif.md`, "Intel Mac").

**Windows x64** is experimental: built from macOS with `./build.sh windows` (mingw-w64), tried under Wine only, movies
skipped. The first trial showed an instructive defect: Rayman stayed stuck after one step or in a fall after a jump. The
function "is the animation finished?" returns one byte, and a declaration expected four. The PowerPC and the ARM fill the
rest with zeros; the x86-64 leaves anything there, and the AI read a random answer. 55 functions were in this case;
`tools/native/check_signatures.py` looks for them. Once they were fixed, the same key sequence gives identical traces in
Wood_10 on both systems (`docs/en/portage_natif.md`, "Windows x64").

### What the port does not do, by decision

* **usnd is not decompiled**: interface only (chapter 9).
* **The reference code is not "improved"**: the original's bugs remain, with rare exceptions specific to the native port
  (right stick, chapter 10); a port that wanted to fix them would do so outside, or behind an option
  (`docs/en/bugs_originaux.md`, "For a port").
* **Nothing proprietary in the repository**: no HD shaders, no executables, no data (`docs/en/shaders_hd.md`,
  `docs/en/hd_xbox360.md`).
* **Nothing added without being asked for**: the Xbox effects are options that are off by default, the finer textures come
  from a pack. The other visible improvements (HD sounds, shadows of the HD version, anti-aliasing, anisotropic
  filtering) are studied and **not done** (`docs/en/plan_ameliorations.md` §6; `docs/en/son_hd.md` §6).

## Where it lives

| | |
|---|---|
| the interfaces | `port/sys/r3_sys.h`, `port/host/r3_host.h`, `port/render/r3_render.h`, `port/sound/r3_sound.h`, `port/video/r3_video.h`, `port/loader/r3_loader.h` |
| the backends | `port/sys/{posix,vita,win32}/`, `port/host/{sdl3,vita}/`, `port/render/{null,vulkan,gxm}/`, `port/sound/{null,sdl3}/`, `port/video/{null,ffmpeg,avplayer}/` |
| the glue | `port/glue/` |
| the Win32 emulation, DirectInput, C++ classes | `port/win32_*.c`, `port/r3_path.c`, `port/dinput8.c`, `port/cpp_classes.c`, `port/cpp_files.c`, `port/r3_services.c` |
| the build | `build.sh` and `run.sh` at the root; in `tools/native/`: `build.sh`, `run.sh`, `build_vita.sh`, `build_sdl3_vita.sh`, `aliases.txt`, `gen_globals.py`, `gen_aliases.py`, `gen_macstr.py`, `inventory.py`, `asmdiff.py` |
| the port's benches | `tools/native/systest.c`, `tools/native/rentest.c`, `tools/native/vita3k_jeu.sh` |
| the packs and movies | `tools/pack/`, `tools/video/convert_films.sh` |
| the profiler | `port/r3_prof.c`, `port/r3_prof.h` |
| the 64-bit check | `tools/check64.py`, `tools/check64_base.txt` |
| the game side of the native port | `src/platform/r3_port.h` (section `R3_NATIVE`), `src/platform/r3_base.h`, `#ifdef R3_NATIVE` blocks of `src/` |
| the findings | `docs/en/portage_natif.md` in full, `docs/en/packs.md`, `docs/en/pack_vita.md`, `docs/en/hd_niveaux.md`, `docs/en/plan_ameliorations.md` |

## What is not established

* **The real game beyond the first levels** is not covered: ten levels loaded directly, 35 s each, Rayman standing still
  (`docs/en/portage_natif.md`, "Risks for the rest of the game").
* **`char` signed or not**: both builds pass `-funsigned-char`, the semantics verified at the bench; it remains "to be
  confirmed against the behavior of CodeWarrior" (`docs/en/portage_natif.md`, "Established").
* **The math library**: about 100 calls to `sin`, `cos`, `atan2`, `pow`… give results different from the MSL in the last
  bit; the decision on a common library has not been made (`docs/en/decompilation.md`, MTH; `docs/en/portage_natif.md`).
* **Two globals for one address** remain for the microphones (`GAM_g_p_stMicroInfo` and `GAM_g_stMicroList`): one function
  would dereference a null pointer (`docs/en/portage_natif.md`, "Saves never written, load menu empty").
* **ASan overflows listed in wave 20** (128-byte copy in `GLD_bCreateViewport`, `fn_vInitSoundStruct`,
  `fn_vInitDeadLoop`, mouse input): their current state is not taken up by the following sections.
* **Windows**: never tried on a real PC; sound, gamepad, movies and other levels not verified (`docs/en/portage_natif.md`,
  "Windows x64").
* **The Vita is measured only at the Wood_10 bench** since the latest fixes; the other levels are measured only under
  Vita3K, whose timings "say nothing about the console".
* **No other platform** than macOS arm64 and the PS Vita has been played in the sources read.
