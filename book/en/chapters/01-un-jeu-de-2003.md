<h1 class="part" id="partie-i">Part I — The game and the method</h1>

# 1. A 2003 game and its Mac version

## One engine, several outfits

*Rayman 3* first came out on PC, under Windows, in 2003. Like many games of its time, it is made
of two very different layers. Underneath, an **engine** written in C by Ubisoft: the object hierarchy,
the mechanics, the collisions, the cameras, the script interpreter, the level loader, the display
driver. On top, **data**: binary levels, textures, sound banks, movies.
The engine talks to the system through a few well-defined doors: Win32 for windows, files and
threads; Direct3D 8 for the image; DirectInput 8 for the keyboard and gamepads; a sound library
from Ubisoft, "usnd", written in C++.

At the end of 2003, the studio Zonic ported the game to the Mac, and Feral published it. Zonic did not rewrite the engine:
it **recompiled** it for PowerPC with CodeWarrior, the compiler of the Macs of the time, and set it on top of
compatibility layers that imitate what the engine expects to find:

- **IndirectX** imitates DirectX 8, and translates its calls to OpenGL;
- **Macdoze** imitates the Win32 services (files, threads, windows, registry);
- **ZonicLib** provides the rest, notably the `CByteSwap` class, which swaps the byte order.

The game logic is therefore **the same** on PC and on Mac. Only display, sound and input go through
different paths.

```text
         PC (2003)                              Mac (late 2003, updated to 1.0.2)
  +----------------------+                 +----------------------+
  |  Ubisoft's C engine  |   same source   |  Ubisoft's C engine  |
  |  compiled for x86    |  ------------>  | compiled for PowerPC |
  +----------------------+                 +----------------------+
  | Win32 | Direct3D 8   |                 | Macdoze | IndirectX  |
  | DirectInput | usnd   |                 | (Win32) | (DX8->GL)  |
  +----------------------+                 | usnd (C++), ZonicLib |
                                           +----------------------+
```

> **Coming from Unity:** imagine a Unity game whose project is lost, with only the version compiled for
> two platforms left. The game code (your scripts, the engine) is the same; what changes is the layer that
> talks to the system and to the graphics card. The whole strategy of this book is to rebuild the former
> and replace the latter.

## Why start from the Mac version

The project's initial plan, in mid-October 2026, treated the Mac version as a mere dictionary of names, and
the Windows version as the behavior reference. On December 4, the Mac 1.0.2 version became the complete
base, for reading as well as for verification. The project's `docs/en/decompilation.md` gives four reasons, and each
of them comes back later in this book.

**The names.** The Mac executable keeps about 6,700 function names in its main fragment, about
2,500 of them from the engine. They are "decorated" in the CodeWarrior manner, that is, they carry **the type of
each parameter**. The Windows executable has only about 200, without types. When you rewrite a function in C,
knowing its name, its parameters and their types in advance changes everything (chapter 2).

**The structures.** The Mac port contains "byte-swap templates": to swap the bytes of the
data read from disk, Zonic described each structure field by field. That makes 215 structures and 1,425 fields,
with their names, which Windows gives nowhere.

**Verification.** The PowerPC binary runs in full in an emulator (below), and each of its
functions can be executed in isolation, on an emulated processor faithful to the G4, then compared bit for bit with the
rewritten version. On the Windows side, code would have had to be injected into the game, with no way of comparing
function by
function reproducibly (chapter 3).

**The code produced is portable.** The result is ordinary C, with no assembly and no dependency on the PowerPC;
a few compilation rules make it exact on ARM64 and x86-64 too.

This choice has a price, which the project accepts. The behavior reference is the pair "Mac 1.0.2 executable and
Mac data": the Mac data date from December 2003 and the executable's engine was compiled in April 2004,
whereas the PC data date from February 2003. Content differences between these builds remain possible.
Floating-point calculations follow the PowerPC (single precision, fused operations), not the PC's x87: a
physics calculation may differ from the Windows version in the last bit. Finally, the code specific to the Mac port
(IndirectX, Macdoze, Zonic's game loop) is not engine code; it is rewritten only where the engine
depends on it.

## The same data, but not the same bytes

The Mac game fits on three CDs: the first carries the installer, the second the sound, the third the videos. On the
installed disk, there is a `GAMEDATABIN` folder that contains the levels, and
a folder of videos.

The comparison with the PC version (the one GOG distributes, extracted from its installer) holds a
surprise. The **format** is the same, but not the bytes:

- the Mac levels (`.lvl` and `.ptr`) are **already big-endian** on disk, whereas those of the PC are
  little-endian;
- the Mac levels were **rebuilt**: `fix.lvl` is dated December 9, 2003 on Mac and February 20, 2003
  on PC, the menus are 512 × 384 on Mac and 320 × 240 on PC, some geometries were redone, and
  some reals differ by one or two units in the last digit (computed on another processor);
- a single difference of **layout** separates the two: a path field, in the header of each level,
  is 1,024 bytes on Mac and 260 on PC (the size of a maximum path in each of the two system layers);
- the sound banks, for their part, are **identical byte for byte** in both versions, in little-endian;
- the videos are not the same: QuickTime and MPEG-4 on Mac, Bink on PC.

Chapter 5 returns to these files in detail. For now, remember one consequence: never mix
the common file of one version with the levels of the other, and the test reference remains the Mac with its own
data. The PC data serve the port, because they are easier to find and because most of the
target machines are little-endian.

## Running the original: rppc

To compare, you first have to run the original. The project relies on **rppc** ("rosetta-ppc"),
an emulator developed separately, in a private repository, that recreates "Rosetta 1" on an Apple Silicon Mac: it launches
a PowerPC application for Mac OS X 10.4 or 10.5 like a native application. Its principle comes down to four
points:

- the whole PowerPC process is emulated: the application, but also the dynamic loader, the system library,
  Carbon, AppKit, QuickTime, taken from a copy of Mac OS X 10.4.11;
- the processor is Unicorn (itself derived from QEMU), fixed to behave like the G4 (PowerPC 7447A) and
  verified by differential tests against a real iBook;
- kernel calls are not emulated: they are converted to the host's macOS kernel;
- the window server and the font server run against a viewer on the host, and OpenGL goes
  native through "gateways" (a reserved instruction followed by a number).

On December 4, 2026, Rayman 3 1.0.2 runs in rppc, with sound and videos: Ubisoft logo, title screen,
menu, name entry, first level.

![The Ubisoft logo, played by the original game in rppc.](../../docs/2026-12-04_video_ubisoft_rppc.png)
<p class="legende">Figure 1.1 — The game's first video, in the original emulated by rppc.</p>

![The title screen of the original game in rppc.](../../docs/2026-12-04_titre_rppc.png)
<p class="legende">Figure 1.2 — The title screen, in the emulated original.</p>

![The first level of the original game in rppc.](../../docs/2026-12-04_niveau1_rppc.png)
<p class="legende">Figure 1.3 — The first level, in the emulated original.</p>

The project uses rppc in three ways, which the following chapters detail:

1. **playing the original**, to see what the game really does;
2. **taking snapshots** (all the registers and all the memory) on entry to chosen functions,
   during a play session, to replay those functions afterwards on a real state. This capture is a local addition to
   rppc, specific to this project;
3. **providing the processor of the benches**: the same fixed Unicorn executes, in the verification tools, the
   original function and its rewritten version.

> **Coming from Vulkan:** think of rppc as a validation layer taken to the extreme. It does not just
> check the calls; it makes it possible to freeze the complete state of the program at the moment of a call and to
> replay it as many times as you want.

## What the project does

The rayman3-source-port project pursues a single goal, written at the top of `docs/en/decompilation.md`: **C code whose
behavior is
equivalent to that of the game, verified against the original Mac PowerPC executable**. It is not a
"matching" decompilation in the sense some projects give the term, which seek to produce the same binary with the same
compiler. Here, the aim is not the same assembly; it is the same **behavior**, bit for bit, on
all the inputs we know how to produce. This is what is called a functional decompilation.

The work was done in **waves**: in each wave, several batches of functions, often entrusted to agents
working in parallel on separate modules, then a complete verification. The first waves
dealt with the "leaves" (functions that call nobody, like those of the mathematics), the next ones
with bigger and bigger functions, up to the main loop of the game. The repository is organized as follows:

| Folder | Contents |
|---|---|
| `src/` | the reference code: one folder per engine module (`mth`, `hie`, `col`, `cam`, `gli`, `ai`…), C verified at the bench |
| `include/` | the structure templates taken from the executable |
| `tools/` | the tools: reading the executable, benches, captures, loader, sound, data |
| `port/` | the native port layer: system, window, rendering, sound, video, loader |
| `docs/` | the findings, with their evidence |

As of this draft, the verification suite counts 2,929 original functions identical bit for bit,
and 3 failures, all explained (chapter 3). The native executable links with no missing symbol, loads the
Mac levels as well as the PC ones, and is playable: the first levels have been played through, some ten levels from later
in the game loaded directly, and 4K rendered at 60 frames per second on a recent laptop.

## What to remember

- The engine is the same on PC and on Mac; only the compatibility layers differ.
- The Mac version was chosen because it keeps the names, the structures, and because it can be executed
  function by function in a faithful emulator.
- The Mac and PC data have the same format, but not the same bytes; the test reference is the Mac with its
  data.
- The goal is not to reproduce the binary, but the behavior, bit for bit.
