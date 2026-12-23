# 1. The original

*[Version française](../01-l-original.md)*

← [Contents](README.md) · next: [Startup and frame loop](02-demarrage-et-trame.md)

---

## In short

*Rayman 3* first came out on PC, under Windows, in 2003. A few months later, a version for Macs with a
PowerPC processor was released. It was not rewritten: it is the same Ubisoft engine, recompiled for another
processor, and placed on two imitation layers. One makes the game believe that it is talking to DirectX 8, the Windows
graphics and input library; the other, that it is talking to Windows itself. The game logic is therefore the same
on both machines; only the display, the sound and the input go through these layers.

The project chose the Mac version as its base, although it is the less common one, for four reasons:

* **it keeps the names**: its program retains the names of several thousand functions, with the type of
  their parameters, where the Windows program keeps almost none;
* **it describes its structures**: to read, on a PowerPC processor, files written for a PC, the Mac port
  embeds a description, field by field, of each structure read from disk;
* **it can be verified**: the Mac program runs in full in an emulator written by the user, and each of
  its functions can be run alone and then compared, bit for bit, with its version rewritten in C;
* **the code produced is portable**: it is ordinary C, without assembly, which also compiles for today's
  processors.

The price of this choice is known and accepted: the reference for behavior is the pair "Mac program 1.0.2 and
Mac data", and not the PC. The Mac levels were rebuilt a few months after those of the PC; the floating-point
computations follow the PowerPC rules. A difference in the last digit from the Windows version is therefore
possible, and accepted.

The project does not stop at the decompilation. Its second goal is a **native port**: running this C code on
current machines, with modern windowing, rendering, sound and videos, each behind an abstract
interface. It is not a static recompilation: no machine code is translated automatically, it is the C of the
decompilation that is compiled. It runs on Macs with an Apple chip and on the PS Vita console, from the player's Mac or PC data.

Two other versions inform the project: the "HD" version released in 2012 on PS3 and Xbox 360 (names in clear,
textures, movies and sounds of higher definition, graphics shaders), and the Xbox version of 2003 (image effects
that the PC and the Mac do not have). **Nothing from them enters the repository**: they are read as a reference, and a tool
can assemble, from the copies that the player owns, an improved data folder, a "pack".

![Title screen of the original, captured in rppc on 2026-12-04](../../docs/2026-12-04_titre_rppc.png)

## In detail

### The PC, then the Mac

According to `docs/en/decompilation.md` ("Why the Mac PowerPC version rather than Windows"):

* the game first came out on PC (Windows, x86, 2003);
* the Mac version is a port by Zonic, published by Feral, at the end of 2003: the same C code of the Ubisoft engine, recompiled
  for PowerPC with **CodeWarrior**;
* two compatibility layers surround it: **IndirectX**, which imitates DirectX 8 (on Mac, it translated to
  OpenGL, `docs/en/shaders_hd.md` §2.4), and **Macdoze**, which imitates Win32;
* the reference chosen is the Mac 1.0.2 executable with the Mac data: build of December 2003, engine compiled in
  April 2004; the reference PC version dates from February 2003.

The dates of the data confirm the gap: the Mac `fix.lvl` is dated "Tue Dec 9 19:09:49 2003", that of the PC "Thu Feb
20 15:01:58 2003" (`docs/en/decompilation.md`, "Mac and PC data", measured on 2026-12-04).

The repository knows two Mac executables (`docs/en/decompilation.md`, "Installing the game in the root"):
`Rayman 3`, version 1.0.2 without CD (SHA-1 `e37ed046…`), which is the reference, and `Rayman 3 (1.0 CD)`, that of the
CD. On the PC side, the GOG version extracted with innoextract gives `Rayman3.exe` (SHA-256 `64deefd3…`), consulted
read-only for the comparisons (`docs/en/decompilation.md`, "Environment").

### Why the Mac: the four reasons, with their figures

`docs/en/decompilation.md` gives the following figures:

* **The names.** The Mac executable keeps about 6,700 function names in the main fragment, about
  2,500 of them from the engine, mangled the CodeWarrior way, therefore with the type of the parameters (example cited:
  `fn_p_stEvalTree__FP20HIE_tdstSuperObject_…`). The Windows executable has only about 200, without types. The
  signatures of the C code and the realignment of the bench arguments come directly from them. The tool `tools/tb_names.py`
  then reread the CodeWarrior traceback tables and took the function table from 6,240 to 6,754 entries:
  IDA had merged 514 functions with their neighbor (`docs/en/decompilation.md`, "Benches").
* **The structures.** The Mac port contains "byte-swap templates" that describe each structure read from
  disk: 215 structures, 1,425 fields, extracted into `include/r3_templates.h` by `tools/templates.py` by
  running the static constructor `__sinit__Rayman3ByteSwap_cpp`. They are **indicative**: "the code is authoritative"
  (`docs/en/decompilation.md`, "Structures"), and several differences were observed during the decompilation
  (chapter 3).
* **The verification.** The PowerPC binary runs in full in rppc, and each function can be run alone
  under Unicorn, with an emulated processor faithful to the G4 and a simple ABI (CFM), then compared bit for bit. On the
  Windows side, the code would have had to be injected into the game under CrossOver, with no way to compare function by
  function reproducibly.
* **The portability.** The C produced has neither assembly nor any dependency on the PowerPC; the compilation rules
  (chapter 12) make it exact on ARM64 and x86-64 too.

The original plan, noted in `NOTES.md` (outside the repository) on 2026-10-13 and cited by `docs/en/decompilation.md`, made the Mac a
mere dictionary of symbols and Windows the reference; the complete switch to the Mac dates from 2026-12-04.

### The accepted limits

`docs/en/decompilation.md` lists them:

* content differences between the Mac and PC builds remain possible (chapter 3 measures them);
* the floats follow the PowerPC (single precision, `fmadds` fusions) and not the x87 of the PC: a physics computation may
  differ from the Windows version in the last bit;
* the code specific to the Mac port (IndirectX, Macdoze, Mac game loop) is not engine code: it is rewritten in C
  only where the engine depends on it. This is why Ubisoft's sound (usnd, in C++) is not decompiled (chapter 9) and
  why the glue of the port redoes in its own way what the class `CMacGame` did (chapter 2).

### rppc: running the original

`rppc` ("rosetta-ppc") is an emulator by the user, a personal project in a private repository. It recreates
"Rosetta 1" on an Apple Silicon Mac: it launches a Mac OS X 10.4 or 10.5 PowerPC application like a
native application (`docs/en/decompilation.md`, "rppc"):

* the whole PowerPC process is emulated (the application, the PowerPC dyld, libSystem, Carbon, AppKit, QuickTime…), from
  a Mac OS X 10.4.11 root copied from an iBook;
* the processor is Unicorn (QEMU), corrected to behave like the G4 (PowerPC 7447A) and checked by
  differential tests against a real iBook;
* the kernel calls are not emulated but converted to the macOS kernel of the host ("darwin-user" layer, on the
  model of QEMU's linux-user mode);
* the window server and the font server run against a viewer on the host; OpenGL goes native
  through bridges.

The project uses it in three ways: playing the original (`tools/rsession.py`); taking snapshots of all
the memory at the entry of the functions already rewritten, through a **local** addition to the clone, never pushed to the rppc
repository; and providing the bench with its processor, the corrected Unicorn built by `tools/build_unicorn_g4.sh`
(chapter 12).

On 2026-12-04, the environment is complete: "Rayman 3 1.0.2 runs in rppc, with sound and videos" — intro
videos, title screen, menu, name entry, first level (`docs/en/decompilation.md`, "Status"). The three captures
in `docs/` date from then:

![First level of the original in rppc, 2026-12-04](../../docs/2026-12-04_niveau1_rppc.png)

![Ubisoft logo movie played by the original in rppc, 2026-12-04](../../docs/2026-12-04_video_ubisoft_rppc.png)

### The working environment

The project disk is in exFAT, without symbolic links or Unix permissions. The guest root and rppc therefore live
in an APFS image, `r3env.sparsebundle`, whose mount point is written `$R3ENV`
(`docs/en/decompilation.md`, "Environment"). It holds the Mac OS X root, the rppc clone, the installer and the copies of the three CDs, the
extracted PC version and the logs and snapshots of the sessions. The game is installed in the guest root by
running the Vise installer of CD 1 **in rppc**; CD 2 carries the sound, CD 3 the videos
(`docs/en/decompilation.md`, "Installing the game in the root").

### The other versions as references

* **PC (Windows).** Consulted freely, read-only, for comparison: data (chapter 3), identical sounds
  (chapter 9), Bink videos with a better picture (chapter 7). The port can also be launched directly on a
  PC installation (chapter 3).
* **HD (PS3, 2012).** The PS3 demo contains all the levels. Its `.dbg` files are a typed map of the
  allocations of each level; the names in clear are in its debug `.lvl` files, and were carried over to
  the offsets of the Mac data for the AI models, behaviors, families, states, animations, sectors and
  cutscenes (`docs/en/format_dbg_hd.md`, "In brief"). Its sounds are at 48 kHz (chapter 9); its shaders
  inform the rendering (chapter 8).
* **HD (Xbox 360, XBLA).** Same content as the PS3, but an **intact** copy, whereas the decrypted PS3 copy has its
  last bytes damaged (`docs/en/hd_xbox360.md`, summary). Its sounds, in XMA2 format, are at the Mac sample rates and
  bring no extra quality (`docs/en/son_hd_xbox360.md`).

* **Xbox (2003).** Studied on 2026-12-14 (`docs/en/xbox_2003.md`, `docs/en/xbox_rendu.md`): little-endian levels with the
  same schema as the PC, 177 textures twice as fine as on PC and Mac (same drawing), 20 movies in 640×480, and
  its own image effects (halo, blurred reflections, per-level grading, outlines) that the port reproduces as
  options, disabled by default (chapter 8). Its sounds bring nothing.
* **Better Rayman 3 HD.** A fan-made texture pack for the PC version: 2,044 images, the priority source of the
  textures of the "remaster" profile (`docs/en/plan_ameliorations.md` §1; `docs/en/packs.md`).

None of this data is distributable; the repository keeps only descriptions of it and tools to read it.
`tools/pack/r3pack.py` assembles a pack in a folder of the player, from their own copies, never in the
repository (`docs/en/packs.md`; chapter 3).

### What the project produces

The project has been called `rayman3-source-port` since 2026-12-23. It is not a static recompilation: no
machine code is translated automatically (`README.fr.md`). It contains two distinct things, not to be
confused:

* **the reference code**, `src/`: C whose behavior is equivalent to that of the game, function by function, checked
  against the PowerPC executable. It reproduces the **bugs of the original** (`sic` comment), listed in
  `docs/en/bugs_originaux.md`; they must not be fixed in it, otherwise the bench would report a difference;
* **the native port**, `port/` plus `src/` compiled in 64-bit: the layer that replaces IndirectX, Macdoze and usnd,
  and the loader that translates the data at load time. It may depart from the original for 64-bit
  or convenience reasons (under `#ifdef R3_NATIVE`), but **without changing the PowerPC assembly** of the functions of `src/`, which
  `tools/native/asmdiff.py` checks (chapter 11).

The code, the tools, the documentation and the translation of the comments were largely written by an AI
(Claude), under the direction of the project's author (`README.md`, "AI disclosure"); this is one more reason to
give so much room to the automatic comparison with the original (chapter 12). The code comments are in
both languages: French first, then English after `EN:`.

## Where it lives

| | |
|---|---|
| the presentation of the project, the use of AI | `README.fr.md` |
| the why of the Mac, rppc, the environment, the installation | `docs/en/decompilation.md` (sections of the same name); older context in `NOTES.md` (outside the repository), `../FAQ.md`, `../ANALYSIS.md` (outside the repository, not read for this manual) |
| the structures extracted from the Mac port | `include/r3_templates.h`, `include/r3_templates.json`, `tools/templates.py` |
| the table of functions and their names | `build/functions.tsv`, `tools/tb_names.py`, `tools/funcindex.py`, `tools/cw_demangle.py` (CodeWarrior mangled names) |
| the sessions of the original | `tools/rsession.py`, `tools/build_unicorn_g4.sh`; rppc itself outside the repository (`$R3ENV/rosetta-ppc`) |
| the HD versions | `docs/en/format_dbg_hd.md`, `docs/en/hd_xbox360.md`, `docs/en/shaders_hd.md`, `docs/en/son_hd.md`, `docs/en/son_hd_xbox360.md`; tools `tools/hd/`, `tools/sound/hx3read.py`, `tools/sound/hxxread.py` |
| the Xbox version of 2003 | `docs/en/xbox_2003.md`, `docs/en/xbox_rendu.md`; tools `tools/xbox/` |
| the data packs | `docs/en/packs.md`, `docs/en/plan_ameliorations.md` §4.1, `tools/pack/r3pack.py` |
| the bugs of the original | `docs/en/bugs_originaux.md` |
| the captures of the original | `docs/2026-12-04_*.png` |

## What is not established

* **The actual difference between the Mac and the PC is not bounded.** The structures have the same layout (a single
  difference, chapter 3), but the levels were rebuilt and the floats are computed differently: the project only
  states that "content differences between builds remain possible" (`docs/en/decompilation.md`).
* **The C++ layer of the Mac port is not decompiled.** The exact order of the startup in `CMacGame::Run` was not
  compared with the one that the glue of the port follows (comment "À FAIRE" (to do) in `port/glue/r3_glue.c`); the role
  of the boolean of `CQuickTimeUtilities::PlayMovie` is unknown (chapter 7).
* **The context from before 2026-12-04** lives in files outside the repository that were not read for this
  snapshot.
* **The HD copies are partial or damaged** on the PS3 side; the Xbox 360 serves as a clean reference for what is
  common. The study of its executable is not done: `docs/en/hd_xbox360.md` §7 says that it was not opened,
  `docs/en/plan_ameliorations.md` §1, more recent, gives it as decrypted outside the repository.
