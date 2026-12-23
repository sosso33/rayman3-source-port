<div class="titre">

# The Rayman 3 engine, read and rebuilt

<p><strong>The Mac version 1.0.2 (PowerPC), its functional decompilation and its native port</strong></p>
<p>A book for developers, to be read in order</p>
<p><em>Draft of 2026-12-12</em></p>

</div>

# Table of contents

- [Before you start](#before-you-start)
- **[Part I — The game and the method](#partie-i)**
  - [1. A 2003 game and its Mac version](#1-a-2003-game-and-its-mac-version)
  - [2. Reading a PowerPC executable](#2-reading-a-powerpc-executable)
  - [3. Proving that a function is the same](#3-proving-that-a-function-is-the-same)
- **[Part II — The engine](#partie-ii)**
  - [4. The engine tick](#4-the-engine-tick)
  - [5. The data and how they are loaded](#5-the-data-and-how-they-are-loaded)
  - [6. The AI and its interpreter](#6-the-ai-and-its-interpreter)
  - [7. The world, the characters, the camera](#7-the-world-the-characters-the-camera)
- **[Part III — Images, sounds and movies](#partie-iii)**
  - [8. The original image: from GLI to Direct3D 8](#8-the-original-image-from-gli-to-direct3d-8)
  - [9. The port's picture: Direct3D 8 emulated, rendered by Vulkan](#9-the-port-s-picture-direct3d-8-emulated-rendered-by-vulkan)
  - [10. Sound](#10-sound)
  - [11. Movies](#11-movies)
- **[Part IV — The port, and what comes next](#partie-iv)**
  - [12. The port: an abstract interface, one backend per platform](#12-the-port-an-abstract-interface-one-backend-per-platform)
  - [13. What remains open](#13-what-remains-open)

<a id="before-you-start"></a>

# Before you start

## Who this book is for

You write games or tools. You probably know Unity, you have written C and a little
C++, you have already pushed triangles through OpenGL or Vulkan, and perhaps read a few lines of
assembly. You have never opened a 2003 engine from the inside, and you would like to understand how
one is rebuilt: not the list of its file formats, but the way it is put together, and what it takes
to make it run again, identically, on machines its authors never saw.

This book follows one game, *Rayman 3*, in one precise version: the one Zonic ported to the Mac at the end of 2003,
updated to 1.0.2. It tells how the rayman3-source-port project read its PowerPC executable, rewrote it in C
function by function, proving each time that the C does exactly the same thing, then took that C out of its
cocoon to turn it into a native 64-bit program, with Vulkan rendering, SDL3 sound and movies decoded by
FFmpeg. That program is what the book calls the **native port**. It is not a static recompilation:
no machine code is translated automatically; it is the rewritten C that is compiled.

## What this book is not

This repository also has a **manual** (`../manual/`), written in parallel: that is the reference work, the one
you open with a precise question. This book is the other thing: it is read **from the first page to the
last**, each chapter builds on the previous ones, it keeps few numbers (only those that carry
an idea) and it explains the mechanisms with diagrams and comparisons.

Both are **derived** narratives. The findings, with their evidence, are in the documents of `../docs/`
and in the project's `../docs/en/decompilation.md`; the code of `../src/` and `../port/` is the final truth. **If this book
contradicts `docs/`, `docs/` is right**, and the book is never cited as evidence of anything.
When the documents say that something is "assumed" or "to be verified", the book says so too.

## How it is organized

**Part I** presents the game and the method: why the Mac version, how to read a PowerPC
executable, and how to prove that a function rewritten in C is the same as the original.

**Part II** opens the engine: what a tick does, how levels are loaded (and why this is
the biggest piece of work in the port), the small computer that runs the characters' scripts, and the world
they live in: hierarchy, sectors, collisions, cameras.

**Part III** deals with what comes out of the machine: the image as the game requested it from Direct3D 8,
the image as the port renders it with Vulkan, the sound, and the movies.

**Part IV** gathers the architecture of the port (one abstract interface per service, one backend per
platform) and what remains open.

Throughout the chapters, callouts like this one translate an idea into terms you may
already know:

> **Coming from Unity:** a callout of this kind relates an engine mechanism to the closest idea in
> Unity, OpenGL or Vulkan. The match is never exact, and the callout says where it stops.

## An example that comes back

One place comes back often: **Intro_15**, the first level where you really control Rayman. It has a
cutscene where Murfy, the little flying character who acts as a guide, explains the controls; platforms
surrounded by water that reflects the sky; a wooden door flanked by pillars; a tutorial that displays
"To jump, press the jump button.", without preventing Rayman from moving. It is also the level where the
native port stumbled most often, and almost every part of the engine has left a mark there: the camera, Murfy's
AI, the sound of the spoken lines, the water reflection, the data loader. When a chapter presents a
mechanism, it will often say where it can be seen in Intro_15.

## Conventions

Function and structure names are those of the code (`fn_vOneTrame`, `HIE_tdstSuperObject`): most of them
come from the Mac executable itself, which kept them (chapter 2). File paths are
relative to the root of the repository. The port's environment variables start with `R3_`. Dates are
those of the project's log, in December 2026.

<h1 class="part" id="partie-i">Part I — The game and the method</h1>

<a id="1-a-2003-game-and-its-mac-version"></a>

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

<a id="2-reading-a-powerpc-executable"></a>

# 2. Reading a PowerPC executable

## What we have in our hands

At the start, there is one file: the `Rayman 3` application, version 1.0.2, as launched on a 2004 Mac.
No source, no debug symbol file. This chapter tells what can be drawn from it, and
why it is far more than what the Windows version gives.

### A PEF container and "fragments"

Mac applications of that generation, when compiled for the Code Fragment Manager (CFM),
store their code in a **PEF** container. A container holds one or more *fragments*; the one that
interests us, the main fragment, carries the engine and Zonic's code. It has two useful sections:

- a **code section**, the PowerPC instructions;
- a **data section**, stored compressed ("pidata"), which contains the global variables, the tables
  of function pointers, the strings, and a list of **relocations** to apply at load time.

The `tools/pefreloc.py` tool decompresses the data section, applies the relocations, reads the imports (the
functions of the system libraries), the exports and the two entry points (main and initialization).
`tools/pefemu.py` loads the result into Unicorn and can execute an isolated function; a call to a
system library is replaced there by an instruction that returns zero. It is the seed of the benches of
chapter 3.

### PowerPC, just what you need

The G4 is a 32-bit **big-endian** processor: the first byte of a word in memory is its most significant
byte. It has thirty-two integer registers (`r0` to `r31`), thirty-two floating-point registers (`f0` to `f31`), and
a few special registers: the condition register `CR`, divided into four-bit fields; the counter
`CTR`, which also serves as the address for indirect calls; the floating-point status `FPSCR`. A function receives its
integer arguments in `r3`, `r4`… and its floating-point arguments in `f1`, `f2`…; it returns an integer in `r3`
and a real in `f1`. These two registers, `r3` and `f1`, are the ones the benches will compare on exit.

Under CFM, one register has an extra role: **`r2` points to the TOC** ("table of contents"), an area in the
middle of the data through which all globals pass. The code reads a global variable through an offset
from `r2`. In this project, the TOC lies 0x8000 bytes from the start of the data section, and some
variables are stored in the TOC area itself.

> **Coming from OpenGL:** the TOC plays the role of the global symbol table of a dynamically linked program (the
> GOT of ELF systems). What to remember is that a global has no fixed address in the code: it is
> found through an offset from a base register, and that register changes from one fragment to another.

CFM has one last peculiarity, which cost the project dearly: **a function pointer does not designate
code**. It designates a *transition vector*, two words that contain the address of the code and the value of `r2`
to load before calling it. All the function pointer tables of the engine (those of the AI in
particular, in chapter 6) are tables of transition vectors, and each indirect call goes through
`CTR`.

## The names: a gift from CodeWarrior

### Decorated names, with their types

The Windows executable has lost almost all its names. The Mac executable keeps about 6,700 of them, and these names are
**decorated** in the CodeWarrior manner, because part of the code is compiled as C++. An example:

```text
fn_p_stEvalTree__FP20HIE_tdstSuperObject_...
^^^^^^^^^^^^^^^  ^^^^^^^^^^^^^^^^^^^^^^^^^^^
function         F: a function; P: a pointer; 20: length of the type name that follows
name             (HIE_tdstSuperObject, 20 characters); then the next parameters
```

The name alone therefore says what the function receives. The C code reuses these signatures, and the bench uses them to
know in which registers to place which arguments.

### The engine's Hungarian notation

The engine follows a strict naming convention, called Hungarian, which says even more:

- the **module prefix**: `MTH_` for mathematics, `HIE_` for the hierarchy, `GLI_` for display,
  `SND_` for sound, and so on (some sixty modules, which chapter 4 sorts by role); the
  AI functions, for their part, often have no prefix;
- after `fn_`, **the return type**: `v` for nothing, `b` for a boolean, `l` for a long integer, `p_st` for a
  pointer to a structure, `x` for a real, `h` for a handle;
- the same convention for variables and fields: `uc`, `uw`, `ul` for unsigned integers of 8, 16
  and 32 bits, `a_` and `d_` for arrays, `g_` for a global.

`GAM_g_stEngineStructure`, for example, reads "GAM module, global, structure". It is a precious aid,
but not proof: the bench has met functions whose name lies. `INT_fn_xTrinomeResolution` carries an
"x" without returning a real, and `int2dB`, with no prefix, returns one. The bench therefore takes the return type
from the name, and, for "x", looks at what the original actually writes (`f1`, `r3` or nothing); when the
C definition contradicts it, the C wins.

### The traceback tables

CodeWarrior leaves, right after the code of each function, a small **traceback table**: a length on
16 bits, then the decorated name preceded by a dot. These tables served the debugging tools; here they serve
to split up the executable. The commercial disassembler used at the start (IDA) had merged 514 functions with
their neighbor and left empty or truncated names. `tools/tb_names.py` rebuilds the list from the traceback
tables: it goes from 6,240 to 6,754 functions.

## The structure templates

The Mac port had to solve a problem the PC did not have: some of the game data are written in
little-endian (the PC format), and the PowerPC reads them as big-endian. To swap them, it is not enough
to reverse the bytes of each 32-bit word: a structure mixes words, half-words, bytes and
strings. So Zonic described **each structure read from disk**, field by field, in "templates" that the
ZonicLib function `CByteSwap::ApplyTemplate` walks through.

These templates are built at startup by a C++ static initializer. `tools/templates.py` executes this
initializer in the emulator and decodes the result into `include/r3_templates.h`: 215 structures, 1,425 fields,
with their type, their arrays and their counters. It is a map of the engine's data that no other version
gives.

The project has learned to be a little wary of it. `docs/en/decompilation.md` says it in one sentence: **indicative only,
the code is
authoritative**. While recompiling, we found missing fields (an array is missing from the geometric object, and everything
that follows is shifted by 4 bytes), lists counted as a single pointer when they take three,
enumerations counted as zero bytes (which shifted every structure containing a transformation), and
wrong signs. The authoritative layout is that of the headers in `src/`, where each structure is defined
only once, in the module that owns it, with offset assertions (`R3_CHECK_OFFSET`) that fail at
compile time if a field is not in its place.

> **Coming from Unity:** the templates resemble what Unity's serializer does when it reads an asset
> file: a type description that guides the reading field by field. The difference is that here the
> description was found by chance, in a byte-swapping utility written for a port.

## What the compiler does behind your back

Reading CodeWarrior's assembly to turn it into equivalent C requires knowing its habits. `docs/en/decompilation.md`
gathers them into compilation rules, which apply to all the project's compilers.

**Fused operations.** The PowerPC can compute `a × c + b` in a single instruction (`fmadds`), with a
single rounding. CodeWarrior uses it often. A modern compiler might do so too, or not, depending on its
options; the result would then differ in the last bit. The project therefore forbids any implicit fusion
(`-ffp-contract=off`) and writes the original's fusions **explicitly**, with the macros `R3_FMA` and `R3_FMS`,
whose operands follow the order of the instruction. The result is the same bit for bit on PowerPC, ARM64 and
x86-64 with FMA.

**Single precision everywhere.** The engine's reals are `float`, and the calculation stays in single precision.

**Conversions from real to integer.** In C, converting a real outside the range of an integer is undefined, and
ARM64 and x86 do not do the same thing. The PowerPC saturates. All these conversions go through
`R3_FloatToS32`, which reproduces the saturation.

**Arithmetic modulo 2³².** CodeWarrior computes integers modulo 2³². A modern compiler considers a
signed overflow "undefined" and takes advantage of it: without an option, clang turned a `--n > 0` into `n > 1`.
Hence `-fwrapv`.

**No assumption about types.** CodeWarrior did not reorder memory accesses according to their types; clang
does (this is called type-based alias analysis, TBAA), and the decompiled code often rereads the same word under two
types. Hence `-fno-strict-aliasing`, and `-fno-delete-null-pointer-checks` so that null pointer tests do not
disappear.

**The compiler's little tricks.** CodeWarrior sometimes moves the read of a field ahead of the null pointer
test that protects it; the C does the test first. It calls two small routines to save and restore the
floating-point registers `f14` to `f31`; there is nothing to write in C for them.

**Byte order.** The C must never depend on byte order: it reads a field, never a byte
of a word.

## Two calling conventions

The original code follows the CFM calling convention, inherited from AIX. The C recompiled by clang follows that of
System V. They differ on a point that matters: under CFM, **a floating-point argument also reserves an integer
register**. A function that receives `(destination, échelle, source)` expects `source` in `r5` under CFM, and in
`r4` under System V. Structures passed by value are another trap: CodeWarrior can pass a
16-byte vector in four registers, where clang passes a pointer to a copy. The "stubs" of the benches
(chapter 3) take care of translating from one convention to the other, based on the decorated name of the function called.

## A reading method

With these tools, reading a function always follows the same path:

1. `tools/fundump.py` lists the functions of a module that remain to be written, with their calls and globals
   annotated, called functions first;
2. `tools/disas.py` gives the annotated disassembly of a function (`tools/ppcdis.py` goes through the LLVM
   disassembler, because capstone does not know some instructions such as `fcmpo`);
3. you write the C, with, before the function, a comment that starts with the **offsets of all its original
   copies** (the same function may appear at several addresses in the executable, with identical code),
   then a line that says what it does;
4. the bench compares it with each of its copies.

The readability rules are written in `docs/en/decompilation.md`: for equal exactness, C that a human can read without
the assembly alongside, explicit names (with "supposé", assumed, when the role is guessed), named constants,
structures rather than pointer arithmetic, and a short comment when a phrasing is there only
for fidelity.

## The trap that keeps coming back: the inverted condition

One reading error comes back so often in the project's history that it deserves to be named right away.
The PowerPC tests a condition in two steps: a comparison (or an instruction followed by a dot, such as
`clrlwi.`, which compares its result with zero) fills a field of `CR`, then a branch jumps according to one bit of that
field. `bf eq` reads "jump if the *equal* bit is **false**". Read backwards, it gives C that does exactly the
opposite of the original, and that compiles, and that runs.

The project's log counts dozens of them. Some had an effect only on rare values; others
broke the game spectacularly, but this was seen only by playing the port, much later: a successful
write of an AI field taken for a fatal failure (the game closed at the first ledge grab), a
condition "the character is within the radius of the waypoint" returned backwards (the Intro_15 camera stayed
frozen sideways). The next chapter explains why a bench, demanding as it is, let them through, and how
they were found.

## What to remember

- The Mac executable is a PEF container; globals go through the TOC (`r2`) and function pointers
  designate transition vectors.
- CodeWarrior's decorated names give the signatures; the traceback tables give the exact split.
- The byte-swap templates describe the structures, but only the code is authoritative.
- The C must neutralize what the modern compiler would do on its own: fusions, overflows, aliasing,
  conversions.
- The most frequent danger is not an obscure instruction, but a branch read backwards.

<a id="3-proving-that-a-function-is-the-same"></a>

# 3. Proving that a function is the same

## The problem

You have just written in C a function of sixty lines, from a disassembly of three hundred instructions.
It compiles. How do you know that it does **exactly** what the original did, on all inputs,
including the last bit of a real, including the way it writes to a global, including what it does
with a null pointer?

You cannot launch the game after each function. You need a way to execute **one** function of the original
and the same function in C, under the same conditions, and to compare. This is the **differential bench**, the
centerpiece of the project. This chapter describes its three forms, from the most mechanical to the closest to the
real game: the
bench on random inputs, the replay of snapshots taken in game, and the graft onto a real state. It ends with the
fourth form of verification, the least expected: the port itself.

## The random bench

![The differential bench.](figures/fig01-banc.svg)
<p class="legende">Figure 3.1 — The differential bench: the same input, two executions in the same emulated
processor, a bit-for-bit comparison.</p>

### Two versions in one processor

The main tool is called `tools/difftest2.py`. It compiles all of `src/` **for PowerPC**, with clang,
targeting the G4, and links the result at a fixed address. It then loads into **the same** Unicorn the original
fragment and this recompiled code. This Unicorn is not the standard one: it is rppc's, fixed to
behave like the 7447A (real conversions, floating-point status register, AltiVec). The two versions
therefore execute on the same processor, a few megabytes from each other.

For each function, the bench **draws cases**:

- a 4 KB test area, filled with values chosen to be interesting: pointers into the area
  itself, small integers, reals with their edge cases;
- the arguments, based on the decorated name (a pointer points into the area, a real goes into a floating-point register);
- the globals **that the function reads**, and only those, drawn at random as well.

It executes the original, resets everything (stack, test memory, and all the registers: the bench's history
shows that "forgotten" registers leaked from one draw to the next), executes the recompiled version, and compares
**bit for bit**: the test area, the globals, `r3` (over the width of the return type) and `f1`. By default, it repeats
until it gets fifty cases where the original executes without a fault during work, two hundred for the complete
suite.

> **Coming from Vulkan:** this is the spirit of a graphics API's conformance tests: you do not reread the
> driver's code, you give it inputs and compare the output with that of the reference, on so many cases that the
> probability of a hidden difference becomes low. The difference is that here the reference is a binary from 2004.

### Calling what does not exist yet

A function calls others. If one of them is not rewritten yet, the bench does not stop: any
call from the recompiled code to a missing function goes through a generated **stub**, which translates the
System V convention into the CFM convention (chapter 2) and calls the original. Both versions then execute **the same
called
code**. This is what made it possible to advance module by module, in any order, verifying each step.

Calls through a function pointer get the same treatment. The C remains ordinary C (`p_fn(…)`); at the
bench only, the indirect call is redirected to a small routine that jumps directly to a recompiled
function, or realigns the arguments for a transition vector of the original. And when the C takes the address
of a function to store it or compare it, the bench substitutes the original transition vector, so that
the pointers stored in memory are those of the game.

The system libraries (memory, strings, `rand`, mathematics) are served **identically** to both
versions by handlers written in Python, and the bench also compares the **call log**: a
function that calls `sprintf` with arguments other than the original's fails, even if its visible result is
the same. A string literal in the C is not at the address of the game's; it is compared by its text.

### What the bench tolerates, and what it cannot decide

A few differences are accepted, because they are not portable anyway: the payload and the sign
of a NaN when several operands are NaN; a read of page zero by the original alone, when CodeWarrior
moved a read ahead of the pointer test; an endless loop on both sides, on a linked list drawn
at random that closes on itself.

A case where **only the original faults** is declared undecidable: it was an invalid input for it, and
only the draws where it executes cleanly are counted. A fault of the recompiled code alone, on the other hand, remains a
failure. And a function for which **no** draw passes in the original is "not verified": nothing has
been compared, it needs a realistic state. This is the typical case of a function that follows three successive
pointers through engine structures: at random, you never land on a valid chain.

### A bench that has to be fast

The complete suite replays several thousand functions. Two ideas make it bearable. First, a
**fingerprint cache**: an original copy is replayed only if something has changed in what
concerns it (the normalized assembly of the recompiled function and of everything it calls, the addresses
used, the signature, the number of cases, the bench version). Then, **parallelism**: compilation is
done once, then the functions are spread over several processes, the longest first. A measurement
from December 8 gives the order of magnitude: on four modules, 385 cumulative seconds went down to 94, mostly
because the inputs are taken from a reserve of random words generated once, instead of being drawn
one by one in Python.

## Real states: capturing during a play session

The random bench has a structural weakness, which the project measured very early: **a condition inverted on
a rare value passes the bench**. If a branch is taken only when a byte is 7 or 8, or when a mouse
is plugged in, a few hundred draws will never see it. You need inputs that the game really
produces.

Hence the capture. A local addition to rppc replaces the first instruction of each targeted function with a
native **gateway**: when the game enters the function, the gateway takes a **snapshot** (all the
registers and all the readable memory pages), then executes the original instruction in a small trampoline and
hands control back. Outside the targeted calls, the game does not slow down. Pages are stored by content: an identical
page is written only once, from one snapshot to the next.

`tools/snaptest.py` then replays each snapshot: it reloads the memory at the same addresses, page by page
on first access (a function touches a few hundred of the some 73,000 pages), executes the original then the C,
and compares the final values of all the addresses written outside the stack, the native calls and the return
registers.

The first captures, on December 4, paid off right away: two real errors that the random bench
let through, two inverted conditions. The following ones found others: a material whose diffuse
color was written to the wrong fields, inverted hardware capability tests, a function ending
taken for dead code. When a difference remained obscure, a **write trace** (each write in a
given area, with the address of the instruction and the caller, in both executions) settled it.

### When capturing no longer pays

Captures are played by hand, in the emulated game: you arm the capture once in the desired level, you play,
you start again. The project wrote a methodical capture plan (`docs/en/plan_capture.md`): for each function
never captured, walk up the call graph to a trigger (an AI identifier used by a
level, a menu action, a type of effect) and deduce a game step from it. The honest assessment is in that same
document: the steps played yielded very little. Changing levels captured 2 functions out of 36 targeted, dying
from hits 0 out of 10. The "assumed" link between a player action and a function does not hold often
enough, because the action does not take the branch that calls the function. Captures stopped on
December 9.

## The graft: building the state you cannot play

The last form of bench combines the two previous ones. `tools/graft.py` calls **any** function,
the original then the C, on the memory of a snapshot taken in game, even if that function was not being
called at that moment. You set the arguments you want, you can prepare several cases, replace with
dummies the functions that would make a kernel call, and measure the **coverage**: the share of the original's
instructions actually executed.

This coverage measurement, added to the random bench as well, gave a clear list: 355 functions never
captured and poorly covered. Wave 10 verified them all by graft, most of them at 90–100% of the original.
For the functions that the game data never use, the state had to be **built**: AI
trees, a camera in shooting mode, links between characters, lights. This wave corrected twelve inverted
conditions that neither the random bench nor the captures had seen.

```text
  random bench          snapshot replay              graft onto real state
  (inputs drawn)        (the game called the         (we call the function
                         function, we replay it)       on a state taken in game)
  fast, exhaustive      realistic, but limited       realistic AND directed:
  on simple cases       to what the player           arguments set, coverage
                        managed to trigger           measured
```

## The original's bugs

A bench that compares bit for bit has an immediate consequence: **the C must reproduce the original's
errors**. Fixing a bug would change the behavior, and the bench would report it as a difference. The reference
code therefore keeps them, with a `sic` comment, and `docs/en/bugs_originaux.md` lists them so that a port
can decide knowingly whether to keep them or fix them behind an option.

The document counts dozens of them. A few examples set the tone:

- a memory copy in the camera which, for the last bytes, advances by **four** bytes each time instead
  of one;
- a color mask of the 16-bit R5G6B5 format where red spills into green;
- a reset of the animation stack sizes that writes zero only to the sizes that are **already** zero, and
  therefore has no effect;
- a table of 32 button masks read up to 63 entries;
- a save decoding into a 1,024-byte buffer that is never enlarged (the game's saves decode to
  510 bytes: the overflow does not happen in practice).

The project has learned not to file things too quickly. An independent audit of this document, on December 8, reread each
entry in the assembly: two entries were wrong, and a third was in fact an inverted condition
**of the C**, taken for a bug of the original. The same misunderstanding happened again later for two
functions of the collision and the AI. The lesson is simple: an "original bug" is a statement about
the assembly, and it is verified in the assembly, not in the C.

## The port as the last bench

One blind spot remained. The benches compare what a function writes to memory; some errors show
only when you play. The most telling case comes from Intro_15. In the native port, after the opening cutscene, the
camera stayed frozen sideways and a black triangle appeared at the bottom of the screen. The cause was an AI
condition, "is the character within the radius of this waypoint?", which returned the opposite of the original. The random
bench reached the comparison only once in 4,001 draws, and the snapshot replay does not compare the
stack, where the function writes its result. In the native build, the character that directs the cameras entered, from
the fourth
tick, a rule it never left again, and imposed its camera on every tick.

This is not an isolated case. By playing the port, nearly ten decompilation errors of this
kind were found: sound types 0 and 2 swapped (the camera stayed frozen on Murfy because the AI was waiting for the end
of a
spoken line that never finished), a successful field write taken for a fatal error, a mask test of a
display module badly translated (the water reflection lost the scenery). Each time, the correction was verified
**against the original**: a graft on real snapshots where the old C fails and the new one is identical. The
port finds the symptom; the original remains the judge.

## Two safeguards for what follows

The native port (part IV) had to modify `src/` for 64-bit: widen fields, replace hard-coded
sizes. How do you know that one of these touch-ups does not change the reference behavior? With
**`tools/native/asmdiff.py`**: after each porting pass, all of `src/` is recompiled for PowerPC and the
assembly is compared, function by function, with the previous one. A successful porting pass leaves the PowerPC assembly
**identical**. The project's log repeats it at each native fix: "PowerPC assembly unchanged".

The other safeguard, `tools/check64.py`, compiles `src/` for x86-64 and ARM64 and lists the
64-bit problems (conversions between pointers and integers, truncations); it also compiles for i386 to verify that
all the layout assertions hold. A new problem is a failure.

## Where things stand

As of this draft, the complete suite gives **2,929 original functions identical bit for bit**, and
3 failures, all explained:

- a function that reads uninitialized memory **in the original** (the result depends on what the bench
  drew);
- a function whose return register is left undefined by a square root from the library, and
  passed on as is by the caller;
- a limit of the bench: CodeWarrior passes a 16-byte vector by value in four registers, whereas the
  bench's clang build passes a pointer to a copy.

## What to remember

- The bench executes the original and the C in the same emulated processor, on the same inputs, and compares bit for bit.
- Functions not written yet are called in the original, which makes it possible to advance in any order.
- Random inputs let through conditions inverted on rare values; snapshots taken in
  game, then the graft onto real state, catch them.
- The original's bugs are reproduced and listed; a bug is proven in the assembly.
- The port finds symptoms the benches do not see; each correction is still verified against
  the original, and leaves the PowerPC assembly of the other functions unchanged.

<h1 class="part" id="partie-ii">Part II — The engine</h1>

<a id="4-the-engine-tick"></a>

# 4. The engine tick

## From launch to the first tick

On the Mac, it is not the engine that starts first, but the `CMacGame` class of Zonic's port: it
prepares the application, reads the settings, then calls `WinMain`, the entry function that the engine expects as
if it were running under Windows. The native port follows exactly the same path: its `main` does what
`CMacGame` did, then calls the game's `WinMain`, rewritten in C in wave 16.

`WinMain` creates the main window, the drawing semaphore (which protects the display against the loading
thread, below), performs the engine's global initializations, creates the Direct3D device, then enters
the **main loop**. This loop has a simple form, in three steps that repeat until the end of the
game:

```text
while exit is not requested and the game is not over:
    choose and perform the right initialization       (fn_vChooseTheGoodInit)
    repeat:
        if exit is requested, or if the step is over: leave the loop
        process the window messages
        if the engine is not paused: play one tick           (fn_vOneTrame)
    perform the matching deinitialization             (fn_vChooseTheGoodDesInit)
```

The engine has a **mode**, stored in its large global structure `GAM_g_stEngineStructure`: running, stopped,
player dead, level change (the comment in the code marks this value as assumed), exit. The
AI scripts and the engine change it; the main loop reacts to this mode between two ticks.

> **Coming from Unity:** the main loop corresponds to the Unity player loop, and a "step" to a
> scene load followed by the frames of that scene. The difference is that there is no per-object life
> cycle (`Awake`, `Start`, `Update`): the engine itself walks through its objects in a fixed order,
> described below.

## What a tick does

`fn_vOneTrame` is the function that is called sixty times per second in the best case. It follows an
unchanging order.

![An engine tick.](figures/fig02-trame.svg)
<p class="legende">Figure 4.1 — A tick: on the left the steps of fn_vOneTrame, on the right what the engine
loop does for each active character.</p>

1. **The engine loop.** A function pointer, which designates `fn_vEngine`, moves the world forward by one step:
   animation, thinking, mechanics and cameras (details below).
2. **The AI orders processed in batch** (`AI_vBatchProccessOrder`; the details of these orders are not
   described in the project's documents).
3. **The buffer swap.** The engine presents the image… **of the previous tick**. The swap happens after the
   world update and before the drawing of the new image, with a synchronization wait (below).
4. **The engine clock** is updated: duration of the tick, "useful" time that the mechanics will use.
5. **The display of each player window.** The engine can handle several players in split screen: it
   draws each window one after the other, in an order that can be imposed. (Split screen is part
   of what the in-game captures have never reached.)
6. **The overlaid objects.** A special window, called "fixed", receives what is drawn on top of the world:
   the interface, the texts.
7. **Reading the inputs**: keyboard, mouse, gamepads. They will be used by the next tick.
8. **Waiting** for the rest of the minimum duration of a tick, if a limit is set.

There is one detail the port had to reproduce: the tick measures its own duration, and if it is abnormally
long during a level change, it reports this to the layer of the Mac port. The game code thus carries,
here and there, the mark of the platform it was compiled for.

## For each character: animate, think, move

The engine loop (`fn_vEngine`) starts by synchronizing the sound (chapter 10). If the game is paused, it
stops there, after putting the camera back in place if a cutscene imposes it. Otherwise, it invalidates all the global
matrices of the previous tick, changes the main character if it was asked to, updates the
**dynamic hierarchy** (chapter 7: the tree of all the objects that move), deletes the temporary objects
of the sectors that have become inactive, then walks through this hierarchy.

The walk first processes the **platforms**, placed at the head of the hierarchy, then the rest,
recursively. For each actor, it computes a "too far" flag relative to the camera's target, its
matrix, then the **characters of its sector**. For a character, the processing is always the same:

```text
animation      the next frame of its current state (or nothing if the frame is skipped)
reaction:
   thinking    the AI reflexes; then its intelligence if no reflex has acted
   mechanics   the dynamics function chosen by the character's mechanical "identity card",
               with the useful time of the tick
light          update of its light
sector         has it changed sector? (a camera without collision takes that of the main character)
```

Several conditions short-circuit this scheme, all read in the code: a frozen character does nothing, a
character marked "no thinking" does not think, the mechanics do not run during a transition or when the
in-game menu is open, a character marked "destroyed at end of action" disappears when its action ends.

When the whole hierarchy has been processed, it is the turn of the **cameras**: either a cutscene imposes its own,
or the camera management computes the current camera (chapter 7). The loop ends by advancing the
animated textures.

> **Coming from Unity:** the order "animation, then scripts, then physics, then camera" recalls the sequence
> `Animator`, `Update`, `FixedUpdate`, `LateUpdate`. Two differences matter. Here, everything is done **character
> by character** (the animation of A, then the thinking of A, then the mechanics of A, before moving on to B), and the
> mechanics advance by one step of the actual duration of the tick, with no fixed step.

## The display, under a semaphore

The display of a player window (`fn_vDisplayAll`) sets the image format (the game switches to black
letterbox bars during cutscenes), prepares the effects, places the camera, sends the visible objects,
then finishes writing. All of this is done **under the drawing semaphore**. Chapter 8 describes what
"sending the objects" means.

During a pause, the pointer of the display loop is replaced by an empty function: the tick no longer draws
anything new and the image stays on screen.

## The transition thread: loading while playing

During some loads, the world does not stop: the engine keeps playing ticks. It manages this
with a **second thread of execution**, the transition thread. At rest, this thread does
almost nothing; it signals that the transition is loaded, and writes a save if it was asked to (it is
the one that writes the `.sav` files). During a load, it takes over:

- it **suspends the main thread** (under several locks: that of the transition, that of the memory, that
  of the sound);
- it imposes on the main character its current matrix, so that it does not fall during the load;
- it plays **one engine tick** itself;
- it hands control back to the main thread, sleeps 3 ms, and starts again.

The drawing semaphore serves this sharing: two threads may want to draw, only one does so at a time.

This thread caused a problem for the port. Some target platforms cannot suspend a thread from
the outside. The port's system layer (chapter 12) therefore does not offer this primitive, and the Win32 emulation
makes do on top of it.

## The pace

How many ticks per second? Two mechanisms of the game decide, and the port has added a third.

**The main loop limit.** A setting of the Mac port, `FrameRateLimit`, sets a minimum tick
duration; if the tick was faster, `fn_vOneTrame` sleeps for the rest.

**Adaptive synchronization.** The buffer swap goes through `GLI_DRV_vFlipDeviceWithSyncro`, which waits
**by spinning** and adapts the pace: as soon as one of the last sixty frames was slow, it settles on
half the display frequency, plus 20%, that is 36 frames per second on a 60 Hz screen. The port's
Direct3D emulation always reports 60 Hz to the game.

This busy wait burned processor time for nothing. The port does not touch the game code: it is its
`QueryPerformanceCounter`, the clock that the loop rereads constantly, that recognizes a series of closely spaced
reads and sleeps a quarter of a millisecond before each of the following ones. The result, measured in a forest
level: half the processor time, for a wait that overshoots its deadline by at most 0.3 ms.

**The port's limit.** The port adds a `MaxFPS` setting (60 by default), applied to the presentation of
each frame.

> **Coming from OpenGL:** the busy wait around the buffer swap is the homemade equivalent of a
> `glFinish` followed by a loop on a clock, at a time when vertical synchronization was not reliable
> from one driver to another. The port keeps the behavior, but makes the loop lazy.

## The engine's large structure, and the modules

Almost all the global state of the engine goes through a single structure, `GAM_g_stEngineStructure`: the engine
mode, the level names, the clock, the number of players and their render windows, the list of cameras,
the object families, the languages, the pause indicator. It is the first thing you learn to read when you
open this engine.

Around it, the code is divided into some sixty prefixed **modules**, which are as many folders in
`src/`. The table below sorts them by role; the following chapters take them up one by one.

| Role | Modules |
|---|---|
| Foundations (the code attaches them to "ACP") | `Erm` (errors), `Mmg` (memory blocks), `HMU` (memory per loading phase), `TMR` (timers), `MTH`, `MAT` (mathematics, transformations) |
| Loading and data | `MNC` (.lvl/.ptr zones), `PLD` (levels, animation banks), `FIL` (files, .cnt archives, GF images), `SAV2`, `SAI` (saves) |
| World and objects | `HIE` (hierarchy), `GAM` (engine objects, loop), `SECT`, `SCT` (sectors), `MC` (main characters), `PO`, `GEO`, `ISI`, `IPO` (physical objects, geometry, baked lighting) |
| Movement | `PLA` (animation), `MOR` (morphing), `DNM`, `MEC` (mechanics), `COL`, `CS`, `ZDX`, `INT` (collisions and intersections), `WP` (waypoints, graphs), `LNK` (links between characters) |
| Behavior | `AI` and its batches (interpreter, conditions, functions, procedures), `CAM` (cameras), `CINE` (cutscenes) |
| Image | `GLI` (display driver), `GLD` (devices, windows), `TEX` (textures), `SHW` (shadows), `AGO` (particles, 2D effects), `WAT`, `HEA`, `fx` (water, heat, grass, fire), `VIG` (loading screens), `M2D` (menus) |
| Inputs, sounds, movies, texts | `IPT`, `INO` (inputs), `SND` (sound interface), `VID` (videos), `FON`, `TXT`, `TFMT` (fonts and texts) |

The names of the AI functions, and of many engine functions called by it, have no prefix:
the code stores them in `src/ai_engine/`, `src/ai_fn1/`, `src/ai_fn2/` and `src/ai_interp/`.

## The memory of a 2003 machine

The recommended Mac configurations ranged from 128 to 256 MB of main memory, and 16 MB of video memory. The
engine therefore does not rely on `malloc`: it divides its memory into **blocks** of fixed size, reserved
in advance, one per use and per loading phase (one block for the "binary" of the levels, one temporary block
for loading the common file, another for loading the level's…). The `HMU` module chooses the current block
according to the phase; this is why the transition thread, above, saves and restores the current blocks
around its tick. The port keeps these blocks **at the sizes of the original**: they are constants of the game, and
touching them without measuring would be risky.

## What to remember

- The main loop chains an initialization, ticks, a deinitialization, and starts again.
- A tick: advance the world, process the AI orders, present the previous image, draw each
  window, draw the interface, read the inputs, wait.
- Each character is processed in one go: animation, reflexes then intelligence, mechanics, light, sector.
- A second thread plays the ticks during transition loads; a semaphore protects the drawing.
- The pace is set by the game itself (limit and adaptive synchronization), which the port reproduces.

<a id="5-the-data-and-how-they-are-loaded"></a>

# 5. The data and how they are loaded

## A level is a memory dump

Most modern engines load a level by **deserializing**: they read a file, create
objects, link them together. The Rayman 3 engine does almost the opposite. A level, on disk, is an **image of
the engine's memory** as it was in the tool that built the level: the structures of the world, in
their place, with their pointers. The loader reads this block in one go, corrects the pointers, and the game uses it
**in place**.

It is fast and simple, on one condition: that the machine that reads has the same idea of the size of a pointer,
of the byte order and of the layout of the structures as the one that wrote. This was true for the PC of
2003. It is no longer true for a 64-bit Mac of 2026, and that is what makes this chapter the longest piece of work
of the port.

> **Coming from Unity:** imagine that instead of reading a serialized scene, Unity copied into memory a binary
> snapshot of all its C++ objects and merely glued the addresses back together. That is what this engine does: the loading
> itself comes down to a read and an address correction.

## The zones: fix, level, transition

The data are divided into **zones**, each made of two files:

- the **fix** (`fix.lvl`, `fix.ptr`): everything that is used in all the levels. Rayman himself, his
  behaviors, the camera, the menus, the fonts, the inputs. It is loaded once;
- a **level** (`<niveau>.lvl`, `.ptr`): the scenery, the characters, the scripts specific to the level;
- a **transition zone** (`transit.lvl`, `.ptr`): what passes from one level to the next.

In the `.ptr` files, the zones are numbered: 0 for the fix, 1 for the level, 2 and 3 for the
transition.

### The .lvl and the .ptr

The `.lvl` starts with the number of "external" pointers (those that designate another zone), then comes the
zone itself, read in one block. The `.ptr` says **where the pointers are**: a number N, then N entries of 8 bytes
(the target zone, and the offset of the word to correct in the loaded zone), then entries of 16 bytes for the
external pointers. Correcting a pointer means adding to it the start address of the zone it targets: it is a
**relocation**, like that of a linker.

```text
  fix.lvl  (memory dump)                     fix.ptr  (where the pointers are)
  +----------------------------------+        N
  | ... 0x00001A40 ...  0x0003F210 ..|        (zone 0, offset 0x0124)
  +----------------------------------+        (zone 1, offset 0x0130)
        ^ offset 0x0124                       ...
        value read: 0x00001A40 = an offset in zone 0
        corrected value: start of zone 0 + 0x00001A40
```

The original's loader (`MNC_fn_pcLoadAreaWithAllocator`) does nothing more. It swaps no byte,
even on the Mac: the Mac data were written directly in big-endian.

### The directory read with a cursor

Once the zone is relocated, you need to know where things are. The functions `PLD_fn_vLoadFix` and
`PLD_fn_vLoadLevel` read a small **directory** at the start of the zone, with a cursor that advances word by word:
a pointer to the list of textures, another to the object families, a table of sizes, the level
header, a loading screen path… This directory is tiny: a little over 20 KB for the fix (0.5% of the
zone), less than 10 KB for a level. A handful of structures are **copied** from the zone to globals
(the player's inputs, the fonts, the random number tables, the list of videos…), less than 25 KB per
zone in all. **Everything else is used in place**: 99.5% of the fix, 99.9% of a level.

The project verified this in the most direct way: it relocated a `.lvl` as the game does, then compared the result
with the memory of a snapshot taken in the game at the same place. The two are **identical**, except for the
words the game wrote afterwards (0.3 to 0.6% of the zone, mostly hierarchy links). The zones are
literally the living state of the game.

### What is inside

Measured without types, the zones have a very particular silhouette:

- pointers occupy only about 2% of the bytes;
- **84 to 88% of the bytes** are in long ranges without any pointer: vertices, indices, normals, texture
  coordinates, animation keys, collision trees. This is the "bulk";
- the part dense in structures makes up 12 to 16% of the bytes, that is half a megabyte to one megabyte per zone.

This silhouette will decide the strategy of the port.

## Byte order, the two versions

### Detecting

The Mac data are big-endian, the PC data little-endian. Detection is trivial and verified on
the 476 `.lvl` and `.ptr` files of the two versions: take the first non-zero word among the first two of the
file; it is small in only one of the two orders, and that is the file's order. A fixed signature in the header
of the levels serves as an additional check.

### Swapping, but not blindly

You might think it is enough to swap each 32-bit word. That is false: about **30% of the words** are not
32-bit words. They are 16-bit indices, colors in bytes, strings. Swapping a list
of 16-bit indices like a list of 32-bit words exchanges the indices two by two. The conversion must be
**guided by the types**, which is what `CByteSwap::ApplyTemplate` already did for the Mac's little-endian data.

The Mac itself swaps only the formats that remained little-endian on both platforms: the
`.cnt` archives, the GF images, the sound banks and the saves.

### What really differs between Mac and PC

`docs/en/donnees_jeu.md` established that a single **layout** difference separates the Mac and PC levels: the path
of the loading screen, in the header of each level, is 1,024 bytes on Mac and 260 on PC. The table
of type sizes compiled into the executable (`PLD_g_stBinaryInfo`) is the same in both executables, and
thousands of structures then follow one another without any shift. Everything else is **content** rebuilt for the
Mac: menus in higher resolution, redone geometries, textures divided differently (two archives on Mac,
one per CD on PC), reals that differ in the last digit. One practical consequence: never mix the fix
of one version with the levels of the other.

The data also have their defects. Each Mac level contains a checksum supposed to be that of the fix:
it never is, because the levels redone for the Mac were not brought up to date. The game displays a
message and continues. In the PC data of a level of the tower, a list of collision edges is too short
and the PC game reads reals as indices; the Mac data, redone, are correct. A native loader for the
PC data must bound these indices.

### The other resources

| Resource | Mac and PC | For a portable reader |
|---|---|---|
| `.cnt` archives | same format, little-endian on both | a single reader |
| Textures | two archives on Mac; one per CD on PC, with duplicates | open both and merge, case-insensitive names |
| GF images | same format | a single decoder |
| Sounds | identical byte for byte | read as is (chapter 10) |
| Videos | QuickTime and MPEG-4 on Mac, Bink on PC | a video layer (chapter 11) |
| Texts | Windows-1252 in the fix, on both | no conversion |

File names differ in case from one version to the other: the port opens everything without regard to
case.

## The 64-bit problem

On a 64-bit machine, a pointer is 8 bytes. Any structure that contains a pointer therefore changes
size and layout: its fields are no longer at the offsets written in the file. The 32-bit memory dump
is no longer a valid image of native memory. The project ruled out from the start the idea of keeping the
program below 4 GB to make pointers fit in 32 bits; the decision, written in `docs/en/donnees_jeu.md`,
is to **translate once, at load time**, from the file layout to the native layout,
swapping the bytes in the same pass.

The study of December 9 (`docs/en/portage_natif.md`) weighed three strategies:

| | (a) Translate everything | (b) Hybrid | (c) 32-bit handles |
|---|---|---|---|
| Principle | native copy of each instance, bulk included | bulk left in the buffer, structures with pointers copied in native layout | zones in an arena of less than 4 GB, pointers replaced by offsets |
| Game code | unchanged | unchanged | thousands of accesses to revise |
| Memory | zone copied in full | 12 to 16% more | unchanged |
| Risk | badly bounded bulk | forgotten pointer, but detected | huge difference in `src/` |

The recommendation is (b), and that is what was built.

![Two ways of loading a zone.](figures/fig03-chargement.svg)
<p class="legende">Figure 5.1 — Top, the original's loading; bottom, the hybrid native loader.</p>

## The .ptr, a completeness oracle

To copy a structure in native layout, you need to know its type. To know its type, you need to
follow the pointers from the roots (the directory read with a cursor), knowing at each step which type each
field designates. This is a **typed traversal** of the zone's graph.

The difficulty is to be complete. And this is where the `.ptr` becomes precious: it lists **each** relocated word of
the zone. A correct traversal must therefore satisfy two properties, without exception:

- each word of the `.ptr` falls in a **pointer field** of a typed instance;
- each pointer field of a typed instance is zero, or a word of the `.ptr`.

Only one exception is known: the value `0xcdcdcdcd`, uninitialized memory
dumped as is, to be translated into a null pointer. With this shape check, **no omission goes unnoticed**:
an instance that does not respect it is rejected, and an unclaimed pointer remains counted.

> **Coming from Vulkan:** this is the principle of a validator: a simple, mechanically checkable invariant, which
> reports any fault without your having to guess where it is. Here, the invariant is supplied for free by a
> file that the game's authors had written for a completely different reason.

### What was blocking

The first attempt, with only the layouts of the headers in `src/`, reached just 10 to 18% of the pointers.
The obstacles, in order of effect:

- the **`void *` handles**: nearly 400 of the 1,338 pointer fields in the headers had no type; the real
  type appeared in a comment or in a cast. Twenty-five annotations were already enough to take a level from
  16 to 45%;
- the **polymorphic fields**, which require a discriminant: the object linked to a superobject according to its type, the
  geometric elements according to their type, the AI nodes according to their type, the bounding volumes (sphere or
  box);
- the **array lengths**, absent from the C types. Guessing them from the name is dangerous: a count error
  and a wrong annotation once produced 665,000 false instances, which the shape check immediately
  reported;
- the **partial headers**, with unknown fields that in fact carried pointers.

### The schema, in three waves

The type schema lives in `tools/loader/schema/`, in Python. Each annotation in it cites the game function that reads
the field. `tools/loader/walk.py` applies it to a zone and measures what it reaches.

- **Wave 17**: the fix goes to 100% of its 18,563 pointers; the levels to 99.9%.
- **Wave 18**: 123 zones (fix, 61 levels, their transitions), 99.996% of the 1.8 million relocated pointers,
  no instance rejected. A **reference translator**, `tools/loader/translate.py`, produces the native image and
  verifies itself: translated back to 32-bit big-endian, it gives the original zone again.
- **Wave 19**: the PC data are read by the same schema (a single difference, the path of 1,024 or
  260 bytes), and the loader moves to C.

The work also corrected `src/` without changing its PowerPC assembly: unknown fields named, a player
input structure longer than its header (the fix copied 6,876 bytes of it into a global that was
only 5,848, an overflow that showed only in native), AI variable buffers rearranged.

## The C loader

The native loader (`port/loader/`) uses only the standard C library. It is largely **generated**:
`tools/loader/gen_loader.py` compiles the schema and the two layouts (that of the file, and the native one for ARM64
or x86-64) into tables of types and fields, plus some twenty rules written by hand for the annotations that
require a calculation (`r3_loader_rules.c`). If a Python rule changes, the generation stops and names the C rule
to review.

Its operation follows strategy (b):

1. the zone's **buffer** keeps the offset of each byte; its scalars are swapped according to their type if
   the byte order of the file is not that of the host;
2. each instance whose native layout differs (any structure that carries a pointer) is **copied**
   field by field into an arena, and its bytes in the buffer are set to zero;
3. a **table** "file offset → native address" retargets all the relocated pointers, including those that
   point inside a structure.

It is verified at three levels: its image is compared **byte for byte** with that of the Python translator on the
62 Mac zones and the 62 PC zones (under AddressSanitizer and UBSan); the Python translator was itself compared with the
rppc snapshots; and the native game runs on it. It loads the fix in some fifty milliseconds, the
largest level, transition included, in less than one hundred.

### Plugging the loader into the game

In wave 20, the loader was plugged into the native game, under `R3_NATIVE`, without changing the PowerPC assembly:
the cursor readers keep a cursor that is a file offset, but read a pointer through the table;
the structures copied to globals are copied at their native size; the header path is 1,024 or 260
bytes depending on the version.

There remained the touch-ups that the game makes **in place** after loading, and that have to be redone on the
native structures:

- the **sound events**: some fields contain, in the file, a 32-bit identifier that the game
  replaces in place with the address of the event, based on offset tables absent from the `.ptr`. In 64-bit,
  the address no longer fits in the field: these fields had to be widened (an identifier / address union) and the
  tables translated;
- the **external pointers** of the level, written into the transition and into the fix, and restored on unloading;
- the **design variables** of the AI (chapter 6), whose offsets, read from the file, assumed
  4-byte pointers: their buffers are rearranged variable by variable.

### What the game revealed

The shape check guarantees that each pointer is found. It does not guarantee that each byte of the **bulk** is
swapped according to the right type. Several defects appeared only when playing, and all look alike:

- two arrays of the collision tree (a 16-bit array, a list of indices packed on one or two bytes)
  had no length in the schema; their bytes were swapped in words of 4 on the Mac data.
  Effect: a read and a write outside an array in the camera collision, and a crash a few
  seconds after the title screen;
- the vector arrays of the AI variables were stored one real per 8-byte word, whereas the game reads
  three contiguous reals. Effect: each vector was read as (X, 0, Y), and yellow lums floated in the sky
  of Intro_15.

Each time, the correction went into the Python schema, the reference translator and the
C loader alike, and the byte-for-byte comparison was redone.

## Saves: another format

Saves (`.sav`) are not memory dumps. `docs/en/format_sauvegarde.md` describes two layers:

- a layer of **encryption and compression**: a key drawn at random on each write, rotated by a few
  bits before each byte and combined by exclusive or; then packets that alternate ranges of zero bytes and
  ranges of bytes written backwards. With the same key, the same content gives exactly the same file again;
- a **content**: a 232-byte header (name of the level to resume, scores, environment reached), the game
  options, then a list of declared fields.

The Mac port keeps the PC format, in little-endian, with two exceptions (vectors and very short
names) that do not affect real saves: they have the same bytes on Mac and on PC.
`tools/savetool.py` reads them, rewrites them to the exact byte, and allowed a telling test: a save modified
to resume in the fourth world, which the original game listed, loaded, and launched in the right level. The bits
that describe the powers and the events already seen remain to be identified.

## What to remember

- A level is a dump of the engine's memory; the loader relocates the pointers and the game uses it in place.
- The Mac data are big-endian, the PC data little-endian; a single layout difference separates them.
- In 64-bit, any structure with pointers changes shape: the port translates at load time, structures copied
  and bulk left in place.
- The `.ptr` lists each pointer: it makes the typing verifiable, and therefore complete.
- The bulk has no oracle as strong; its type errors were seen by playing.

<a id="6-the-ai-and-its-interpreter"></a>

# 6. The AI and its interpreter

## Scripts are data

In Rayman 3, almost everything that "decides" is written in a script language, not in C: the behavior
of Rayman (jumping, grabbing a ledge, gliding), that of Murfy during the tutorial, the enemies, the
mechanisms of the scenery, and even the invisible character that directs the cameras and the cutscenes of a level. These
scripts were compiled by Ubisoft's tools into **trees**, stored in the data zones (chapter 5), and
the engine contains a small **interpreter** that evaluates them at each tick.

The engine's C code, for its part, provides hundreds of bricks that the scripts call: conditions
("is a voice sound playing?"), functions that return a value ("the nearest character"),
procedures that act ("play this animation"), accesses to engine fields (position, speed). This is
why the decompilation of the AI represented such a large share of the work: the functions without a module
prefix, most of them AI bricks, numbered in the thousands at the start of the project.

> **Coming from Unity:** think of C# scripts compiled not into machine code, but into a syntax tree
> stored flat in a data file; and of a single `MonoBehaviour`, written in C, that walks through this tree at
> each `Update`, calling native methods by their number.

## A tree of 8-byte nodes

A tree is a sequence of **8-byte nodes**, stored in prefix order (a node, then its arguments, then the
rest):

```text
 +----------------------------+------------------+---------+--------+
 | parameter (32 bits)        | nodes to skip    | depth   | type   |
 | identifier, constant       | (computed at the |         |        |
 | or reference               |  first skip)     |         |        |
 +----------------------------+------------------+---------+--------+
   bytes 0-3                    bytes 4-5          6         7
```

The **type** of the node (its last byte) chooses, in a table of 42 evaluation functions, what to do
with it: keyword (if, else, and, or…), condition, operator, function, procedure, meta-action, engine field,
reference to a variable, constant, end of tree, subroutine call. The conditions, functions and procedures
are themselves stored in tables **by identifier**: the node's parameter says which one to call. All
these tables contain function pointers, and each call by the interpreter is an indirect call.

The **depth** acts as parentheses. The arguments of a node are the nodes that follow it with a
depth one notch greater; the argument ends at the first node that is not deeper. Skipping an
argument (for example the "else" branch of a test) therefore requires walking through the nodes until the
right depth is found again. The interpreter does this walk once, then **memorizes** the number of nodes to skip in the
node itself (bytes 4 and 5, zero as long as it has not been computed). The trees, in memory,
therefore change slightly during play.

An evaluation returns a typed value (`tdstGetSetParam`): an integer, a real, a vector, a reference to a
character, to a superobject, to an action… A function or a procedure receives the node that follows its own, and reads
its arguments by evaluating them in turn.

## Models, minds, behaviors

Around the trees, the engine organizes the AI in layers:

| Object | Role |
|---|---|
| **AI model** | shared by all the characters of the same type: two scripts (intelligence and reflexes), the description of its variables, its macros |
| **Script** | a list of **behaviors**, and the starting behavior |
| **Behavior** | a list of **rules** (trees), and a **schedule** (one more tree) |
| **Mind** | specific to each character: its model, its current intelligence and reflexes, the memory of its variables |
| **Action table** | the actions launched by the rules and still in progress, with their parameters |
| **Macro** | a subroutine, called from a rule |

At each tick, the processing of a character (chapter 4) goes through its **thinking**: a counter decides whether the
brain must compute this tick; if so, the **reflexes** are evaluated first, and the **intelligence** only
if no reflex has acted. Evaluating the intelligence means evaluating the rules of the current behavior, one after
the other, until an end: end of the tree, stop, change of behavior, end of action. A rule can change
behavior ("switch to hanging mode"), launch an action that will last several ticks, call a macro.

The names of these objects say a lot. In the port's traces, you see Rayman go from `YAM_C_Init` to
`YAM_C_Attente`, the camera go from `CHR_Mario` to `ODA_Mario`, Murfy execute `NIN_C_Murfy_MoveInFrontOfRay`.
These names do not come from the Mac version, which does not have them: they come from the 2012 HD version, whose
levels keep buffers of debug names. The project established the correspondence instance by instance
between the HD levels and the Mac levels (`docs/en/format_dbg_hd.md`), and can thus name in clear the models, the
behaviors, the families, the states, the animations, the sectors and the cutscenes. The variables, the
macros and the waypoints remain nameless.

## The design variables

The scripts have variables, which the code calls **design variables** ("dsgvar", for *designer
variables*). Each model declares its own: a type and an offset in a buffer. Each character has three
buffers: the model's default values, its initial values, its current values. There are integers,
reals, vectors, references to characters, lists, and arrays.

These variables are where the scripts communicate. An example seen in Intro_15: the character that directs
the cameras (`ODA_Director`) holds a **counter** in its variable 190. Each cutscene launcher adds 1 to it
at the start and removes 1 at the end; Murfy's help and others do the same. As long as the counter is not zero, a
macro of the director displays the black letterbox bars and hides the score counter; when it returns to
zero, it removes them. The black bars of a cutscene are therefore not a setting of the cutscene: they are
a shared variable, held by different scripts.

## Engine fields, errors

The scripts also read and write engine **fields**: the position of a character, its speed, its
orientation, the system date and time… A table of twenty pairs (read, write) serves them. The
scripts' assignment operator writes a field and checks that the write succeeded; a read-only field triggers
**error 34** of the error handler (`Erm`), and for an error of this rank, the engine calls an exit
function that **closes the game**.

This is exactly where an inverted condition in the C made the most noise. In the port, the game closed
cleanly, without a message, the first time Rayman grabbed a ledge. Rayman's "ledge grab" rule
is the first, in the fix, to write a field (the gamepad vector); the C took any **successful**
write for an error. The correction was verified by graft on a real snapshot, with nodes
built for both cases.

## What the AI taught the project

### One function, dozens of identifiers

The same C function often serves dozens of AI identifiers: a "multiplayer" procedure answers to
identifiers 680 to 692, a graph function to identifiers 173 to 180. Capturing the function once therefore
says nothing about the other cases. The project added to rppc a capture **by identifier**: the function is taken
once for each new type and parameter of the node that precedes it. `tools/ai_usage.py` lists, level by level,
the identifiers that the trees really use, which also made it possible to know which ones are **never**
used by the data (70 whole functions fall into this case, and are verified only at the bench).

### A missing function shows

The native port first ran with missing bricks: the interpreter then skipped their arguments without
storing anything. The effect is sometimes subtle. During the Intro_15 tutorial, Murfy **trembled** in front of Rayman. His
behavior compares two directions and flips one of them if the angle exceeds 90 degrees, before positioning himself.
The functions that compute this angle (identifiers 268 to 270) were not written: with no result, the direction
changed from one frame to the next, on a cycle of four frames. Once these functions were written and verified (at the
bench, then by graft on a snapshot of Intro_15), Murfy stays still, at the position and heading of
the original.

Another example: on the title screen, the Hoodlums (the game's enemies) never fired. The condition "is a
user event of the animation set?" stores its result in a variable; the original returns false
only if this storing fails, the C returned false when it succeeded. This condition is used in most levels; correcting it
brought back other effects linked to animations.

### Pointers hidden in integers

The AI is the part of the code most affected by the move to 64-bit, because it stores pointers in
32-bit integers:

- the parameter of a node is sometimes an identifier, sometimes a reference (a macro, a constant vector, a
  character): in native, it is a union, and the loader translates the references (chapter 5);
- the value returned by an evaluation also carries references; when a function found no
  character, it wrote a "null" on **4 bytes**, and the 8-byte pointer kept the upper half of a
  previous value. Effect: a crash on a new game, right after entering the name. A macro
  (`AI_M_vSetNullRefParam`) now writes a true null pointer in native, and the same code in 32-bit, in eighteen
  places;
- the variable buffers counted 4 bytes per pointer; they are rearranged at load time;
- a sound event reference went through a 32-bit integer before being dereferenced by the condition
  "is this sound playing?".

None of these corrections changes the PowerPC assembly: in 32-bit, the union, the macro and the widened type
come back exactly to the original code (chapter 3).

### The empty slots

In native, the AI tables are generated globals, and 149 of their pointers remain null, for lack of corresponding
C. `docs/en/portage_natif.md` examined them all: they are functions that are empty in the original,
functions that no level uses (Bézier curves, Xbox region…), a field never called, or the end
of a table declared too large, which actually overlaps other tables. None has any effect. The port
reports them once if they are called.

## What to remember

- Behaviors are trees of 8-byte nodes, in prefix order, with depth standing in for
  parentheses.
- The type of a node chooses its evaluation function; its parameter chooses the C brick by identifier.
- A character has reflexes and an intelligence, made of behaviors, rules and actions; its
  design variables also serve to communicate between scripts.
- A wrong or missing brick shows in game, sometimes from afar; the correction is proven against the original.
- The AI stores pointers in integers: this is the heart of the 64-bit work.

<a id="7-the-world-the-characters-the-camera"></a>

# 7. The world, the characters, the camera

## Everything is a superobject

The world of Rayman 3 is a **tree**. Each node is a *superobject* (`HIE_tdstSuperObject`), and a
superobject does almost nothing by itself: it carries a **type** and a pointer to **the linked object** (a
character, a sector, a geometric object…), it has a parent, siblings and a list of children, a **local
matrix** and a **global matrix**, bounding volumes (one for display, one for collision), a mask
of draw modes and flags.

> **Coming from Unity:** a superobject is very close to a `GameObject` with its `Transform`: a position in
> a hierarchy, a local matrix and a world matrix, and a main component. The difference is that it has only
> one "component" (the linked object, designated by its type), and that this component, when it is a character, itself
> carries a dozen blocks.

Two subtrees matter more than the others. The **dynamic world** gathers everything that moves: the
platforms at the head, then the actors, including the characters and the camera. The **sectors** divide the static
space of the level. Chapter 4 showed how the tick walks through the dynamic world: the platforms
first, then the rest, stacking the matrices along the tree.

## The sectors

A level is divided into **sectors**. Each sector knows which characters are in it, which static lights
illuminate it, which neighboring sectors are visible from it (its "graphic neighbors"), with which
sectors it is in activity or sound interaction, at what distance the view stops (its far plane) and which
type of camera it prefers. A sector also has an **activity**: the characters of inactive sectors are not
processed, and the temporary objects in them are deleted.

At each tick, each character tests whether it has changed sector. When the main character changes
sector, the engine reinitializes the sectors that are not in the activity list of the new one. The display, for
its part, starts from the camera's sector and sends its graphic neighbors.

This division explains two defects of the native port, both stemming from the same cause: a **partial view**
of the sector. The original code often accessed the sector through homemade structures that described only the
useful fields, the rest being filled with "unknown" bytes. In 32-bit, these views lined up. In 64-bit, the
sector's pointers grow, and a view that skips unknown bytes reads in the wrong place:

- the **far plane** of a sector was read in the lower half of a pointer, which gave a distance
  of about −0.03 instead of 0 ("no limit"). The neighboring sectors and their characters, eliminated by the visibility
  test, appeared only at the last moment;
- the **number of graphic neighbors** was read in the list of static lights: zero neighbors. Now Murfy, when
  he flies, catches the lums (the objects the player collects) by looking for "the nearest character"
  in his sector **and its neighbors**. Looking only at his own sector, he missed most of the lums
  stored in a neighboring sector.

In both cases, the correction replaced the partial view with the real structure, with a static assertion,
without changing the PowerPC assembly. The project drew a rule from it: a single definition per structure, and partial
views replaced one by one with typed fields.

## The characters: an engine object and its blocks

A character is an **engine object** (`tdstEngineObject`), divided into blocks that each module reads in its own way:

| Block | Contents |
|---|---|
| standard game | family, model, identity, customization bits and flags (frozen, no mechanics, destroyed at end of action…) |
| 3D data | current state, family, object tables, channels, animations |
| dynamics | the mechanics: speeds, forces, mechanical identity card, collision report |
| brain | the AI mind (chapter 6) |
| camera information | parameters and working data, for a character that is a camera |
| collision set | the detection zones and their activation lists |
| path, light, sound, microphone, sector | the waypoints followed, the light carried, the attached sounds, the listener, the current sector |

### Families, states, animations

The characters of the same **family** share their **states**. A state designates an **animation**, and
transitions to other states. An animation acts on **channels** (roughly the bones of a skeleton), and at
each frame, an **object table** says which geometric object to display on each channel. The `PLA` module reads
the animation, interpolates between the keys, handles the secondary animations; `MOR` does the morphing from one object to
another. Animations can carry **events**: a sound to play, a "user event" that the AI
reads (this is how the Hoodlums know when to fire), a cutscene marker.

### The "always" objects

Some objects do not exist at load time: a projectile, the fists that Rayman throws. The engine creates them
during play from a model, in a pool of so-called "always" objects. On creation, it copies blocks
of the model. This is where a hard-coded 68-byte copy turned out to be wrong in native: it stopped in the
middle of the pointers of the collision set. The first fist thrown after loading touched the scenery, the
following ones went through it, up to 18 meters beyond the stained-glass windows of the Intro_17 tower. The copy now uses
the real size of the structure, and three other copies of the same kind were corrected at the same time.

## The mechanics

The **mechanics** of a character are chosen by its mechanical **identity card**: a type, which designates a
dynamics function in a table, and parameters. Each tick, the function receives the character's
dynamics and the useful time elapsed, in seconds. The `MEC` module handles the obstacles there: the ground, the walls, the
ceilings, the cliffs, climbing, swimming.

An example with numbers, because it shows what is expected of a faithful engine. When Rayman glides (his
"helicopter" flight), gravity is zero and the vertical speed is brought at each step toward −4 m/s, with a
geometric decay of the difference (the factor, 0.95, comes from the fix). In the port, Rayman barely fell:
−0.20 m/s at 60 frames per second. The "speed" field that the AI reads was taken from the dynamics at a 32-bit
offset, and in native, a pointer placed before it shifted it by 4 bytes: the vertical component read was the
horizontal speed. After correction, the measured speed converges to −4.0 m/s, as in the original.

## The collisions

The static geometry of a level is stored in an **octree**: a tree that divides space into cubes, each
leaf listing the faces it contains, with indices packed on one or two bytes. The characters
test their **spheres** against the faces and the edges. The obstacles met during a tick are stored
in a static table of at most 75 elements, shared with the camera collision.

Around each character, the **collision set** describes detection **zones**, which the code sorts into
four kinds (ZDD, ZDE, ZDM and ZDR) and activates or deactivates according to the state. A fist, for example, marks one
of its
zones as deactivated on its return; this was precisely what the 68-byte copy did not reset.

Surfaces have a **game material**, which combines a collision material and a sound material. The latter
serves the sound: it is what chooses the noise of footsteps according to the surface touched (chapter 10).

## The waypoints and the graphs

Scripted movements follow **waypoints** linked in **graphs**. The Hoodlums find
their way by a shortest path in a graph. Murfy's flight in Intro_10 follows a graph of 143 nodes, and
his lines, the tutorial texts and the closing cutscene are triggered by the **types** of the nodes he
passes through.

There too, the native build stumbled on a view: two AI functions read their first argument as a list of
types, whereas it is a graph. In 32-bit, the offsets coincided; in 64-bit, the type of each point was
always zero. No more spoken lines, no more texts, and the end of Intro_10 never came.

## The camera is a character

The Rayman 3 camera is not a separate object: it is a **character** (`StdCamer`), with a family, an
AI and behaviors. Its behaviors carry names like `CHR_Mario` or `ODA_Mario` (the camera that follows
Rayman from behind) and `ODA_Look` (that of the look-around key). The `CAM` module provides it with
what no script can do alone: the angle constraints, the speeds, the avoidance of obstacles by the
camera, and several "shooting" camera modes.

Above it, in each level, an invisible character, the **director** (`ODA_Director`), can impose
its will: it forces the camera during certain sequences, and keeps the counter of the cutscenes in progress
(chapter 6). Finally, a **cutscene** can directly impose a matrix on the active camera; a negative
scale on the X axis of this matrix requests a mirrored image. The engine even keeps, in its debug
keys, the possibility of typing "reverse" on the keyboard to invert the mirroring of all the cameras.

It is this chain that froze the Intro_15 camera in the port: the director, misled by an inverted
condition, never left its effect rule and imposed its camera at each tick (chapter 3). To track this
kind of problem, the port writes, on request, a line at each change of behavior of each actor,
with the flags and the variables of the camera (`R3_TRACE_CAM=1`).

## The cutscenes

A cutscene (`CINE` module) is a set of **animated actors**, with start and end sounds. The
opening cutscenes of Intro_15 follow one another in sequences, launched by launcher characters; the
last one has no camera channel, and it is the AI (the director and Murfy) that holds the camera during that time.
The **voices** are lip-synchronized by **phonemes**: the sound of the spoken line carries markers, and the
engine reads the last phoneme met to choose the mouth to display.

## The effects

The particles and the small 2D effects go through the `AGO` module, in three generations visible in the code:
creation functions per particle type, a block allocator with handles (`AGO2`), and C++ classes
(`AGO3`), some thirty of them, each with its processing, display and destruction methods. The sparks,
the smoke of the fists, the crosshairs on targets, the "+10" display and the score counter are among them. The surface
effects (water, fire, grass) are other C++ classes, rewritten in C with their method tables.

The port showed that these classes also had their original bugs. The smoke of the fists stores its sprites
with an index taken modulo 64, whereas it has only 50 of them per side: the last ones fall outside the object. In native,
with objects laid out differently, this write overwrote the method table of the neighboring object, and the game
crashed. In native, the indices wrap
modulo 50; the reference code keeps the modulo 64 (`docs/en/bugs_originaux.md`).

## Saving and restoring during play

The `SAI` module saves and restores engine values at precise moments: on loading a level, on the
player's death. Its entries
designate any field and copy a number of raw bytes from it; in 64-bit, the size changes when the targeted
field is a pointer, and the loader must know this.

## What to remember

- The world is a tree of superobjects; the dynamic world is walked at each tick, platforms first.
- The sectors divide space, decide what is active and what is visible.
- A character is an engine object made of blocks: standard game, 3D, dynamics, brain, collision, sound…
- The camera is a character with an AI; a director and the cutscenes can impose it.
- Partial views of structures, correct in 32-bit, were the first source of errors in the native build.

<h1 class="part" id="partie-iii">Part III — Images, sounds and movies</h1>

<a id="8-the-original-image-from-gli-to-direct3d-8"></a>

# 8. The original image: from GLI to Direct3D 8

## Three levels

The engine never speaks directly to the graphics card. Between its objects and the pixels, there are three levels:

```text
  world objects (superobjects, geometry, materials, lights)
        |
        v
  GLI   the engine's display driver: visibility, lighting, materials, textures, effects
  GLD   the devices and the render windows ("viewports")
        |
        v
  Direct3D 8, fixed pipeline    (on PC: the real one; on Mac: IndirectX, which translates it to fixed OpenGL)
```

The `GLI` code that was rewritten is that of the DirectX 8 version of the driver. On the Mac, it calls the method
tables of Direct3D exactly as on PC; it is IndirectX, underneath, that translates to OpenGL. The project
drew a fidelity rule from this, written in `docs/en/shaders_hd.md`: **the reference is Direct3D 8 in fixed pipeline**,
not the Xbox or HD versions of the game, which had their own shaders.

> **Coming from OpenGL:** if you knew OpenGL before shaders, you know this world: `glLight`,
> `glMaterial`, `glFog`, and texture stages combined by `glTexEnv`. Direct3D 8 in fixed pipeline is the
> same thing with other names: *render states*, *texture stage states*, a light structure and a
> material structure. No shader is written by the game.

## What the game really asks for

Before writing the port's rendering, the project made a **survey**: it ran the native game on the menu
for 600 frames with a Direct3D emulation that counts everything, then on eleven levels. The result is
reassuringly modest.

- **Draws**: almost only indexed primitives, in triangle lists and strips; a few
  draws from memory for 2D.
- **Vertex formats**: a 2D format already transformed (screen position, color, one texture
  coordinate: about two hundred draws per frame in the menu), a few 3D formats, a format without color for the
  shadow volumes, and a two-stream declaration (position, normal and three sets of coordinates in one, the
  color in the other).
- **Textures**: 24 and 32 bits, from 128 to 512 pixels per side, with several reduction levels (mipmaps).
- **Blending**: opaque, classic transparency, multiplication by the destination color, addition.
- **Depth**: "less than or equal", "equal" and "always".
- **The stencil**: increment and decrement, for the shadows.
- **Texture stages**: at most a few operations, always the same. The game code sets only
  constants, `DISABLE`, `SELECTARG1` and `SELECTARG2`, `MODULATE`, `MODULATE2X`, `ADD` and `BLENDCURRENTALPHA`.
  The more exotic operations of Direct3D 8 (bump mapping, premodulation) are **never** requested.
- **Fog**: linear, computed per vertex.
- **Lighting**: few lights (only one, directional, in the menu), never more than eight at a time.

This survey set the specification for the port's rendering (chapter 9): we do not emulate all of Direct3D 8, we emulate
**what this game uses of it**, and we can prove it.

## Light: mostly baked

The scenery of Rayman 3 is lit **in advance**. Each vertex carries a color computed outside the game (the code
calls it "RLI"; the `ISI` module manages them, one table per level of detail), and part of the scenery also receives
a **lightmap**, applied on the second texture stage with the `MODULATE2X` operation.
The engine even contains, in the `RAY` module, the calculation of this precomputed radiosity; the in-game captures
never saw it called.

Dynamic lights are added on top, and the way GLI sets up Direct3D depends on the object:

| Case | Where the color comes from | The lights |
|---|---|---|
| scenery with baked colors | diffuse and ambient = vertex color | diffuse divided by two |
| object without baked colors | everything comes from the material | diffuse divided by two |
| character | like an object without baked colors | divided by two, point lights ignored |
| world sprite | lighting off | — |

Why divide the lights by two? Because the final image goes through a `MODULATE2X`, which multiplies by
two. The study of the shaders of the Xbox and HD version showed that these versions do the same thing differently: **both
families share the same color scale**. For an object without baked colors, the Direct3D
formula and the Xbox one are even identical term by term.

One detail of GLI mattered a lot for the port. When an object is enlarged, its normals (transformed as
Direct3D does, by the inverse transpose of the matrix) get shorter, and the lighting drops. GLI compensates: it
**multiplies the color of the lights by the maximum scale** of the object's matrix. The next chapter tells
what happens when you forget the inverse transpose and keep the compensation.

## Fog

Fog is **linear, per vertex**. The start of the fog is extrapolated so that the density is zero at
the camera, and the fog color is **halved for the characters**. These two behaviors
seem arbitrary; they are those of the original, and the port keeps them.

## Several passes over the same geometry

Some surfaces are drawn **several times**: one pass for the texture, another for the next stage,
one for the lightmap, sometimes a second mesh, each time with a depth test of "less than or equal" or
"equal". The technique assumes that each pass produces **exactly** the same depth for the same vertex.
That was true for the fixed pipeline of 2003; it is not necessarily so for a shader compiler of 2026
(chapter 9).

## Mirrors and water

The platforms of Intro_15 are surrounded by water that reflects the sky. This water is a **mirror**: when a
surface of this kind is visible, the engine computes a camera symmetrical with respect to its plane, and sends the scene
a second time, seen from that camera.

Two tests decide what goes into the reflection. First, the engine projects the mirror's bounding box onto the
screen, and draws the reflection only if this box is not empty. Then, each module of an object carries a
mask of draw modes; depending on one bit of the view's mask, the engine keeps one or the other of two modes, and the
reflection is sent with this bit removed. Two decompilation errors, one in each test,
turned the water of Intro_15 into a black puddle, then into dark purple water that reflected only the particles;
one of them also made duplicate surfaces flicker on the pillars of the door. Both were
corrected, and verified against the original on the five functions that do this mask test.

## Shadows

The characters' shadows are **geometry**: the `SHW` module draws shadow objects under the
characters, and the game also uses **shadow volumes** marked in the stencil (increment, decrement), with their
own vertex buffers. Nothing is computed with a shadow map, unlike the HD version, which adds
cascaded dynamic shadows (chapter 13).

## The water and heat effects, and IndirectX's capabilities

The driver contains two more ambitious effects: `WAT`, an animated wave texture for the water, and `HEA`, a
distortion of the image by heat. They ask Direct3D for particular texture operations, and the game
first queries the **capabilities** of the device. On the Mac, IndirectX does not report them all: the snapshots
of the original show that both effects are **disabled** in the Mac version, and that the ripples in the water and
the light reflections do not appear there.

The port reproduces IndirectX's capabilities, to stay faithful to the Mac. A variable (`R3_CAPS_PC=1`) gives the
game the capabilities of a PC, which turns these effects back on.

## What IndirectX left in the code

The GLI of the Mac version calls Direct3D 8 **as IndirectX translated it**, with two differences that a real
Direct3D would not reproduce, and that `docs/en/bugs_originaux.md` lists:

- a draw from memory with a **stride of 0** between the vertices: IndirectX takes the size of the current vertex
  format, whereas Direct3D would repeat the first vertex (and the copy quad would be invisible);
- the 32-bit images passed to the function that fills a surface are stored **in PowerPC words** (bytes
  A, R, G, B), whereas Direct3D expects little-endian words.

The 24-bit images have their own trap. The Mac's GF image loader stores the planes of the file in reverse
within each pixel, and IndirectX read the result as a big-endian word. The port had ignored this at first:
in the first sessions played, the forest was bluish and the red lums were blue, because red and
blue were exchanged in most of the textures of the scenery and the characters. The Ubisoft logo and the
loading screens, for their part, turned yellow, for a related reason.

> **Coming from Vulkan:** these are exactly the format problems you meet when writing a texture
> loader: `B8G8R8A8` versus `R8G8B8A8`, words versus bytes. Here, the difficulty is that you have to reproduce not
> the format of the file, but the way a translation layer from 2003 interpreted it.

## And the 2D

The menus, the texts, the health bars, the sprites and the screen effects go through the same driver, with
vertices already transformed into screen coordinates. The sprite generator is an impressive function: it
reserves more than 400 KB of local variables on the stack, which forced on the port a minimum stack of 8 MB for
all its threads (chapter 12).

## What to remember

- GLI programs Direct3D 8 in fixed pipeline; this is the fidelity reference, even on the Mac.
- The game uses only a small part of Direct3D 8, and a survey makes it possible to prove it.
- The scenery is lit in advance (per-vertex colors, lightmaps); the dynamic lights are
  divided by two then doubled by `MODULATE2X`.
- Mirrors, multiple passes and shadow volumes rely on the depth and the stencil, and require an
  exactly reproducible depth.
- The Mac version has its peculiarities (IndirectX's capabilities, byte order of the images), and the port keeps them.

<a id="9-the-port-s-picture-direct3d-8-emulated-rendered-by-vulkan"></a>

# 9. The port's picture: Direct3D 8 emulated, rendered by Vulkan

## Keep the game's code, replace what lies beneath

The `GLI` code of chapter 8 is reference code: verified at the bench, it calls the Direct3D 8 method tables at the
exact places where the original called them. The port does not touch it. It gives it a **fake Direct3D 8**, and
translates what it receives to a rendering interface of its own, behind which a **backend** talks to a real graphics
API.

```text
  src/gli (game code, unchanged)
      |  Direct3D 8 calls through the method tables
      v
  port/glue/d3d8.c          fake Direct3D 8: resources in memory, device state
      |  compact state + draw
      v
  port/render/r3_render.h   the port's rendering interface
      |
      +--> vulkan/   Vulkan 1.1 (MoltenVK on macOS): one uber-shader, one pipeline cache
      +--> null/     draws nothing, counts the calls
```

**The fake Direct3D** (`port/glue/d3d8.c`) keeps the resources (textures, surfaces, vertex and index buffers) in
ordinary memory: when the game "locks" a texture, it receives a real pointer and writes into it. It also holds the
device state: *render states*, texture stage states, matrices, lights, material. At each draw, it builds a **compact
state** and sends it, with the vertices, to the rendering interface. Modified texture levels are converted to
`B8G8R8A8` and sent at the first draw that uses them.

**The rendering interface** (`port/render/r3_render.h`) was redesigned on 10 December from the listing of chapter 8.
It keeps Direct3D's conventions, so that the translation stays mechanical: "row vector" matrices, `0xAARRGGBB`
colors, Direct3D 8 enumerations with their SDK values, pixel centers at integer coordinates. The compact state fits
in one structure: blending, depth, culling, stencil, alpha test, fog, lighting, and four texture stages with their
samplers.

> **Coming from OpenGL:** this is the approach of translation layers such as those that run old Direct3D games on
> Vulkan: you do not need to understand the game, only the API it calls. The difference is that here the API to
> emulate is reduced to what the listing showed, which makes the work finite and verifiable.

## One uber-shader for the fixed pipeline

Vulkan has no fixed pipeline. The backend (`port/render/vulkan/`) emulates it with **a single pair of shaders**,
`r3_fixed.vert` and `r3_fixed.frag`, which receives for each draw a block of constants describing the fixed state:

- the vertex shader reproduces the transformation and the lighting formula of Direct3D 8: material color sources,
  per-light ambient, range, attenuation, spotlight cone, clamping, linear fog per vertex or by table, generated
  texture coordinates (for chrome);
- the pixel shader executes the texture stages (`MODULATE`, clamped `MODULATE2X`, `SELECTARG`, `ADD`…), the specular,
  the fog and the alpha test.

What cannot be a constant (blending, depth, stencil, faces, vertex layout, primitive) selects a Vulkan **pipeline**,
kept in a cache by key. Vertices, indices and constant blocks go into **ring buffers**, one set per frame in flight
(two frames in flight). The game draws into an offscreen back buffer, at its own resolution; at presentation, that
buffer is copied with scaling into the swapchain.

Without a window, the backend draws offscreen and can write PNG captures (`R3_RENDER_CAPTURE`), which makes it
possible to compare a frame of the port with a capture of the original automatically. The first try, on the main
menu, gave a mean difference of 2.6 out of 255 from the original's picture in rppc; 4.8 on the title screen, whose 3D
background then came out a little darker than the reference.

## The fidelity gaps, and their lesson

### Normals

The first serious gap was found **by reading the shaders of the HD version**, not by playing. The vertex shader
transformed normals by the world-view matrix. Direct3D 8, like fixed OpenGL, transforms them by the **inverse
transpose** of that matrix, and the game turns renormalization off. For an object scaled up by a factor s, the
original normal therefore has a length of 1/s, and the port's a length of s. Add the GLI's compensation, which
multiplies the lights by s (chapter 8): the port's diffuse lighting was wrong by a factor of **s²**. A rock scaled up
twice was lit four times too strongly; a colored light saturated on it instead of tinting the precomputed colors. It
was the prime suspect for the bluish tint of the stones in Intro_10.

The fix computes the normal matrix on the processor, at each draw, and passes it to the shader. A second, smaller gap
followed: a vertex without a normal must have a **zero** normal (only ambient and emissive count), not (0, 0, 1).

### Multiple passes

On the pillars of the gate in Intro_15, whole triangles flipped from one frame to the next. The game redraws the same
geometry in several passes, with a "less or equal" or "equal" depth test (chapter 8). Under MoltenVK, the vertex
shader, compiled separately for each pipeline with fast-math optimizations, did not always produce **exactly** the
same depth from one pass to the next. A single word was enough: `invariant gl_Position`, which forces the compiler to
compute the position the same way in all shaders. Thin streaks remain where the data has distinct, nearly coplanar
faces.

> **Coming from Vulkan:** `invariant` is a qualifier that is easily forgotten, because it only serves techniques with
> several passes over the same geometry. The engines of 2003 lived on them; as soon as you emulate them with distinct
> pipelines, it becomes indispensable.

### Orientation

The move from Direct3D's conventions to Vulkan's was verified, camera orientation included: no flip was needed.

## Performance

### Measuring

The port has a performance bench of its own. `R3_RENDER_STATS=1` gives the frames per second, the backend's time, and
the **GPU duration** of each frame, measured by two Vulkan timestamps. A variable (`R3_REFRESH_HZ`) changes the
refresh rate announced to the game, which makes it possible to lift the game's own limiters in order to measure.

The first series of measurements, on 11 December, on an entry-level MacBook Air M3, gave a clear result: **4K holds
60 frames per second**, only just in the heaviest level when the machine heats up. About 380 draws per frame, 30 to
60 pipelines, a single render pass. Above all, **the whole cost is on the GPU**, and it follows the number of pixels;
the processor (the engine and the Direct3D translation) stays under 1.3 ms per frame.

### `discard`, on a tile-based GPU

Why was the GPU struggling? Because the only pixel shader contained the **alpha test's `discard`**, for all draws. On
a tile-based GPU (Apple's, and most mobile GPUs), a shader that can reject a pixel prevents hidden surface removal:
each overlapping layer is computed in full. A trial without `discard` (wrong, since it breaks the alpha test) divided
the GPU time by nearly three in a forest level.

The first fix compiles **two variants** of the pixel shader from the same source, with and without `discard`. The
pipeline key takes the variant with `discard` only when the alpha test is active with a function other than "always";
otherwise the test never rejects anything, and the picture is unchanged **by construction**. The GPU time of the
forest level in 4K was halved.

### Specialization

The second fix went further. Interpreting the four texture stages at every pixel, from a block of constants, is
expensive: a trial with a shader reduced to "texture × color" (wrong, too) showed that this was most of the remaining
cost. Vulkan offers a clean solution: **specialization constants**. The operations and arguments of the stages, the
specular and the fog become constants fixed when the pipeline is created, and enter its key. The compiler keeps only
the useful path.

The verification followed the project's method: a temporary trial decoded the constants as the shader does and
compared them with the block at each draw, on seven levels and the menu, without a single difference over hundreds of
thousands of draws; then captures. Measured in 4K, alternating the two versions on a loaded machine, the GPU time of
the forest level goes from 14 to 2.1 ms. The number of pipelines increases (from 44 to 65 in this level), but their
total creation time does not change: a specialized shader compiles faster.

> **Coming from Unity:** this is the principle of shader variants and keywords (`multi_compile`): a single source,
> compiled into as many versions as there are combinations in use. Vulkan does it without a preprocessor, when the
> pipeline is created, and only for the combinations the game really asks for.

### Clearing

A last, more modest gain: the game clears its target once per frame. MoltenVK translates the explicit clear into a
full-screen draw; the backend recognizes a clear of the whole target before any draw, and has it done at the opening
of the render pass (`loadOp` set to CLEAR). The next step, not writing depth to memory at the end of the pass, is
**not** done, and `docs/en/portage_natif.md` says why: the pass does not know, when it opens, whether it will be the last
of the frame on that target (a mirror or a texture render target can cut it and reopen it).

## Memory

At the start, the port took about 450 MB in a forest level, for a game designed for 128 to 256 MB. The breakdown
pointed out the culprits:

- the **ring buffers** of the renderer, reserved in advance at generous sizes (176 MB in all), while the highest need
  measured over eleven levels was much smaller. They are now sized to the need and **grown on demand**; before, a full
  buffer silently lost a draw;
- MoltenVK's **Metal argument buffers**, disabled at startup on Apple: 45 MB less, and slightly faster rendering;
- the **texture copies** in the fake Direct3D, freed as soon as the texture is sent to the GPU (the game always
  rewrites a whole level; a read-back would be reported, and has never been seen).

Result: about 245 MB in the same level. A peak internal to the Metal driver, at each load, remains unexplained; it is
specific to macOS and will have to be looked at again on another backend.

## The window and full screen

The game always renders at **its** resolution, the one chosen in its menu. The port's full screen is the desktop's,
without a display mode change: the picture is scaled at presentation, proportions kept, with black bars. The host
layer holds a "logical size" that the game sees, and converts the mouse. A window larger than the screen (a resolution
in Retina screen pixels, for example) is shrunk instead of being cut off.

## What to remember

- The game's rendering code stays intact; a fake Direct3D 8 translates it to a rendering interface of its own.
- An uber-shader emulates the fixed pipeline; the non-programmable states select a pipeline kept in a cache.
- Fidelity hangs on details: the inverse transpose for normals, `invariant gl_Position`.
- On a tile-based GPU, `discard` and the interpretation of the stages cost the most; two variants, then
  specialization, divide the GPU time without changing the picture.
- Memory is measured and broken down before it is optimized.

<a id="10-sound"></a>

# 10. Sound

## A decision: usnd is not decompiled

The sound of Rayman 3 goes through **usnd**, Ubisoft's sound engine, written in C++. The game talks to it through a C
interface (`SND_fn_…`) and a few C++ methods. Part of this interface, the part that only reads usnd's structures, is
game code, rewritten in `src/snd/snd.c`. The rest, about fifty functions, is in usnd.

The project took a clear decision: **usnd is not decompiled**. Its interface is kept, as the game sees it, and a
modern audio library takes its place behind it. Before a line was written, two inventories were made
(`docs/en/son_usnd.md`): all the game's calls to usnd, and all the behaviors the player hears.

```text
  src/ (game, including src/snd/snd.c)
      |  53 usnd functions called by the game
      v
  port/glue/snd.c         game-side glue: actor types, actors, channels, handles, semaphores,
      |                   volume lines, jingles, theme, microphones; well-formed objects where snd.c reads them
      v
  port/sound/r3_sound.h   abstract sound layer: banks, events, volumes in dB, voices, 3D, markers
      |
      +--> null/          silence, consistent state
      +--> sdl3/          software mixer (banks and decoders in port/sound/common/, standard C)
```

> **Coming from Unity:** the glue plays the part of the `AudioSource` API and of the mixer groups as your scripts see
> them; the backend is the audio engine underneath. The difficulty is that the game does not merely ask for sounds: it
> **waits** for them to finish, and its scripts depend on it.

## The usnd model, seen from the game

usnd organizes sound into objects that the game manipulates through handles:

- **actor types**: sound effects, voices, music, ambience, menu. Each carries a volume line and about fifteen
  callbacks to the game;
- **actors**, one per sound object (a character, or "no object" for music and menus);
- **channels**, one per pair (object, event type), which carry the sounds in progress;
- **events**, which the game designates by a reference, and which say what to play;
- **semaphores**: at most N sounds of a category at the same time;
- **microphones**, that is, listeners, with their own callbacks.

A request returns a **handle**: a number from 2 up for a started sound, 1 for an executed stop, −2 if nothing was
done. The game then queries the state of the handle: in progress, stopped, unknown.

### Callbacks: usnd queries the game

The opposite direction matters just as much. To place a sound in 3D, usnd asks the game, through callbacks, for the
position and velocity of the object (in 16.16 fixed point), whether the object is audible from a microphone (same
sector, or sector in sound interaction), and what its own attenuation is. One callback is particularly pretty:
**switch 1** asks the game for the **sound material** of the surface touched by the character (ground, wall, ceiling),
and that is how the sound of footsteps changes with the surface.

## What must be preserved

The audible behaviors are many, but a few of them hold up the game's logic:

1. **The end of sounds is awaited.** The AI ("is a voice playing?"), the semaphores and the jingles wait for a sound
   to finish. A pause does not make it finish.
2. **Sounds follow animations.** One sound per pair (object of the animation channel, event type), and several sounds
   at once possible on a channel.
3. **Volume lines** go from 0 to 127, converted to decibels by a table of the game; music is halved during a jingle.
4. **Pauses nest** (menu, loss of focus), and everything stops at a level change.
5. **The musical theme** can be set aside, then restarted.
6. **3D**: position, velocity, objects inaudible outside the sectors in sound interaction, panning cut by some
   cinematics.
7. **Lips** follow the phonemes of the spoken lines.

### The silent backend is not so simple

The first backend plays nothing. But what must it answer when the game asks "has this sound finished?" If the sound
is "in progress until it is stopped", the AI, the cinematics and the jingles stay blocked forever. If it is finished
as soon as it is requested, a test made in the same tick already sees it finished, whereas usnd, which defers playback
to the next synchronization, would say it is in progress. The rule adopted: **a voice is in progress until the
backend's next update**, that is, until the start of the next tick. A variable gives each voice a fictitious duration,
to exercise the waits.

## The banks

`docs/en/son_banques.md` describes the data precisely enough to write a reader, and everything it states is proven by a
reference reader (`tools/sound/hxread.py`) on **all** the banks.

- One `.hxc` **bank** per level, plus one for the fix and two for transitions: serialized objects one after another,
  then an index at the end of the file. Everything is little-endian, and the files are identical on Mac and PC.
- The **sound itself is outside the banks**, in two large files made of RIFF files laid end to end: `Data.hos`,
  16-bit PCM loaded into memory; `Data.hst`, about 500 MB of a 4-bit "Ubisoft ADPCM", read as a stream. In all, more
  than seven thousand distinct sounds, more than eight hours.
- **Events** have only two types in the data: play, or stop. What they target is a sound, a weighted **random draw**,
  a **switch** (the ground material), or a **theme program**.

### Ubisoft's ADPCM

The codec of `Data.hst` is a modified variant of G.721: frames, subframes, an encoder state stored in each frame
header, stereo optionally coded as mid and side. The project read through the usnd code in the Mac fragment, then
**emulated** that code to obtain a reference: the port's C decoder is **bit-for-bit identical** to the emulated
original decoder, on the 5,696 sounds of the file. Along the way, the study found in the original a bound that never
acts, a read past the end of a subframe for the last codes of a sound, and, on Mac only, pairs of samples stored in
reverse order in memory, unless there is downstream processing that the project did not follow.

## Musical themes: a virtual machine

The music of Rayman 3 is not a list of files to loop. A **theme** is a **program**, compiled for a small virtual
machine of usnd: bytecode, a string table, handlers. The instructions are jumps, assignments, comparisons, pushes,
calls to handlers and methods, and an operand can be a resource identifier: that is how a theme designates its
**parts** (pieces of music).

The project had a rare stroke of luck: the Mac version contains, next to the compiled theme manager, its **"editor"
version**, with the **script source in clear text** and the compiled listing, instruction names included. The complete
operation can be read there:

- to play a theme is to hand it to the **theme manager**, which asks the theme for its next part, its volume and the
  duration of its fade;
- at the end of a part, the manager chains the next one **without a gap**;
- to change theme, it does a **fade** (a 100 ms timer lowers the volume down to −25 dB), or waits for the end of the
  current part, depending on the transition;
- when stopping, it plays the **exit part** if the theme has one;
- a **marker** met in the music writes its name into a variable of the manager.

The 803 themes of the levels (264 distinct themes, copied into each bank that uses them) come for the most part from
**one and the same template**: only the identifiers of their parts change, and their size depends only on the number
of parts. About forty are exceptions, written by hand for precise moments (the introduction, the skate, the menus);
the port's virtual machine executes them all as they are.

> **Coming from Unity:** think of an `AudioMixer` driven by a small interactive music script, in the manner of
> adaptive music middleware: a current state, transitions, intro, loop and exit parts. Here, that script is bytecode,
> and the port executes a minimal version of it.

### What the port does with it

The SDL3 backend takes over the role of the theme manager: a single audible theme, a fade or a handover at the end of
a part, an exit part (only eight themes have one), a theme requested during the exit that waits for it to end. A
**minimal virtual machine** executes the initialization of the programs and their requests for parts. The exact
sequence of the bytecode of themes with several parts is still, according to `docs/en/son_banques.md`, to be read.

Three episodes show why it is necessary to go that far:

- on the title screen, without a virtual machine, the music **looped on its one-second introduction**;
- at the start of a level, the theme is requested **twice in the same tick**: without a manager, two pieces of music
  overlapped;
- in Intro_20, a theme, present as two programs, contains a part of **ten samples**; the mixer ended the theme when a part finished before the
  game had supplied the next one. It now returns one frame of silence. Out of nearly eight hundred programs, these are
  the only two with so short a part.

### Markers and the dance

Music markers are not decorative. In the level Menu_00, little characters, the teensies, dance. Their script turns
their channels according to a phase that advances two full turns every eight musical markers. Without markers, the
period stayed at a provisional value, and the dancers turned **eight times too fast**. The backend now returns the
markers of the audible theme, the glue stores them in the slots that the AI reads, exactly as the corresponding usnd
method does, and the dance follows the tempo.

The **phonemes** of the spoken lines go the same way: the last phoneme met is read by the engine to animate the lips.

## 3D

The SDL3 backend positions the sounds, and the gaps with usnd showed up in the cinematics. Three points had to be read
in usnd's code:

- the 3D volume applies only to sounds that carry a certain flag, and the panning only to those that carry another.
  Murfy's lines do not carry the first: they are **never attenuated** by distance. The backend cut them beyond
  64 meters;
- each object can have its own **attenuation**, given by a callback of the game;
- audibility by sector is tested on **all** the microphones.

The voice semaphore, for its part, refuses a line while one of Rayman's voices is in progress, exactly like the
original.

## Finer sound, later

The 2012 HD version has the same banks, the same events, the same recordings, but encoded in ATRAC3 at 48 kHz, from
better-defined sources: the useful band rises to about 15 kHz, against 5.5 or 11 kHz on Mac. `docs/en/son_hd.md`
recommends using it **as an option** and **by substituting only the samples**: the banks, events and themes of the Mac
are kept, and the playback of a sound is replaced by its HD version, after a conversion done once outside the game.
The Xbox 360 version, on the other hand, brings no additional quality.

## What to remember

- The original sound engine is not decompiled: its interface is kept, and a modern backend serves it.
- The game waits for sounds to end; a backend, even a silent one, must hold a consistent state.
- The banks are read and decoded identically to the original, proven on all the sounds.
- The music is a program for a small virtual machine; its markers even drive animations.
- The 3D gaps are read in usnd's code, not guessed.

<a id="11-movies"></a>

# 11. Movies

## What the game asks for

Movies are the most "Mac port" part of the game. The code that starts them (`src/vid/`) is Zonic's: for a named
movie, it looks in the video folder for a file `<nom>_<langue>.smil`, then `<nom>.mov`, then `<nom>.mp4`, and calls
`CQuickTimeUtilities::PlayMovie`, a function of the port's library. That function returns when the movie has ended or
been interrupted by a key or a click.

Movies play at two moments: at startup (the logos of Ubisoft, Feral and Zonic), and **on leaving a level**, when the
AI has recorded a movie to play after it. An AI procedure that would play a movie right away exists, but it is
**empty** in this version.

## Three kinds of files

| Source | Movies | Picture | Sound |
|---|---|---|---|
| Mac `.mov` / `.mp4` | introduction, trailer, logos, small movies | MPEG-4 at 320 × 240 (one logo in Sorenson), the Feral logo at 1024 × 576 | in the file |
| Mac `.smil` | the menu movies and a few others | a `.mov` without sound | one `.mp3` per language |
| PC `.bik` | all the movies, except the two logos specific to the Mac | Bink at 320 × 400, the 4:3 picture in the center, **better than the Mac's** | one track per language |

The `.smil` is a small multimedia description file: it associates a picture and a sound chosen by language. The
project verified that track k of a Bink file corresponds to language k + 1 of the Mac's SMIL files, by correlating the
sound envelopes (0.997 on the diagonal, at most 0.86 elsewhere).

It also found that, in the Mac copy used, the mp3 files of three menu movies have their first 256 kilobytes
unreadable: the decoder resynchronizes further on, and the sound would be offset. It may be a defect of the copy;
`docs/en/portage_natif.md` says that this is **to be checked on the original disc**.

## The port's video layer

The port applies the same architecture as everywhere else (chapter 12): an abstract interface, one backend per
platform.

- `port/video/r3_video.h` defines a **decoder**: open a movie (with, optionally, a separate sound file that replaces
  the movie's sound, and a chosen sound track), pull the frames in `B8G8R8A8` with their timestamp, pull the sound in
  interleaved 16-bit;
- the `ffmpeg` backend relies on the FFmpeg libraries, which read the Mac's MPEG-4 and Sorenson as well as the PC's
  Bink; the `null` backend skips the movies;
- a **common player** (`port/video/common/r3_movie.c`) replaces `PlayMovie`. It reads the `.smil`, **prefers** a
  `.bik` of the same name if it finds one in the PC video folder it is pointed to, displays the picture in the center,
  in the shape of the movie (4:3 for the PC movies, 16:9 for the Feral logo), with black bars.

> **Coming from Unity:** this is the role of a `VideoPlayer` that would render into the main camera's target. The
> player does not draw by itself: it goes through the port's rendering interface, which lends it the whole back buffer
> for the duration of the movie, then gives it back to the game.

### The clock and the sound

A video player needs a clock. The port's is **the sound played**: a frame that is late relative to the sound is
skipped. Without sound, it takes the system clock.

The movies' sound raised a concrete problem. The game's SDL3 backend opens its audio device in a way that refuses any
other stream. Movies therefore have their **own logical device**, opened at the first movie (even before the game's
sound is initialized, since the logos play at startup) and closed with the last. The movies' volume is that of the
game's "sound effects" setting, converted by the same decibel table as the rest of the sound.

When the window loses focus, the movie pauses, sound included, and the clocks are shifted by the duration of the
pause; the click that gives focus back does not skip the movie.

### Interrupting

All movies can be interrupted from the keyboard, as in the original; the port's player accepts the interruption only
after all keys have been released. `PlayMovie` receives a boolean whose role is not known (it is in Zonic's library,
outside the executable); it is false for two logos and true for the third, and the port does not read it.

## A movie in the middle of a game

The complete path was verified in a forest level, with the game's sound running: a movie is requested as the AI
procedure would do it, the level reloads, and on leaving it, the game itself pauses its musical theme then stops it,
the movie starts with its own sound alongside the game's mix, can be interrupted from the keyboard, and the level
starts again with its music.

A licensing remark closes `docs/en/portage_natif.md` on this subject: the version of FFmpeg installed by Homebrew is
built under the GPL. For a distribution, an FFmpeg build under the LGPL, limited to the useful decoders, will be
needed.

## What to remember

- Movies are started by code specific to the Mac port, and play only at startup and on leaving a level.
- Mac and PC have different files; the port reads both, and prefers the PC's picture.
- An abstract decoder, an FFmpeg backend, a common player that draws and is heard through the port's layers.
- The clock is the sound; movies have their own audio device.

<h1 class="part" id="partie-iv">Part IV — The port, and what comes next</h1>

<a id="12-the-port-an-abstract-interface-one-backend-per-platform"></a>

# 12. The port: an abstract interface, one backend per platform

## From a reference to a program

At the end of wave 10, the project had something precious and a little strange: thousands of C functions proven
identical to the original, but which ran **only in the bench**, called one by one, each missing function being supplied
by the emulated original. To make a program of them, three things were needed: that the whole game be written, that the
C compile and link for a modern machine, and that something replace what the game expected from the Mac of 2003.

The path, as the project's log tells it, took a few very dense days:

| Step | Result |
|---|---|
| Native skeleton | all of `src/` compiles for ARM64; linking lists 1,552 missing symbols |
| Generated globals | the original's 1,218 global variables defined with their initial values, from the data section |
| Waves 11 to 14 | the last functions of the game written and verified; the port's layer written opposite them |
| Linked executable | ARM64, no missing symbol |
| 64-bit pass (wave 15) | from 237 64-bit problems to 6, PowerPC assembly identical for all functions |
| Startup (wave 16) | `WinMain` rewritten; the game creates Direct3D (emulated) and stops at the loading of the fix |
| Native loader (waves 17 to 20) | the fix and the levels load, Mac and PC alike; the game loop runs |
| First games | Vulkan rendering, SDL3 sound: we play, and we fix what we see |

## The principle: nothing talks to the system, except a backend

The port obeys a simple rule, written at the head of each of its interfaces: **no code outside a backend calls a
platform API**. Neither the game, nor the Win32 emulation, nor the Direct3D translation calls SDL, Vulkan, pthreads or
FFmpeg. They call an interface of the port, and each platform supplies the backend of that interface. The backend is
chosen **at build time**, by a variable of `tools/native/build.sh`.

![The layers of the port.](figures/fig04-couches.svg)
<p class="legende">Figure 12.1 — The game calls what it believes to be Win32, Direct3D 8, usnd and QuickTime; glues
and emulations translate to abstract interfaces; backends, chosen at build time, talk to the
platform.</p>

| Interface | Role | Backends today |
|---|---|---|
| `port/sys/r3_sys.h` | threads, locks, conditions, waiting, clock | `posix` |
| `port/host/r3_host.h` | window, display modes, events, keyboard, mouse, gamepads, vibration | `sdl3` |
| `port/render/r3_render.h` | rendering (chapter 9) | `vulkan`, `null` |
| `port/sound/r3_sound.h` | sound (chapter 10) | `sdl3`, `null` |
| `port/video/r3_video.h` | movie decoding (chapter 11) | `ffmpeg`, `null` |
| `port/loader/r3_loader.h` | zone loading (chapter 5) | only one, in standard C |

> **Coming from Unity:** this is the idea of the platform abstraction layers of a commercial engine: the game is
> written once, and each console receives its implementation of the basic services. The difference is that here the
> "game" was not written for this abstraction; it still believes it is talking to Windows. The whole work consists in
> giving it a convincing enough Windows, built on top of the abstraction.

### Why such a thin system layer

The system layer offers only what is strictly necessary, and this is deliberate. Some of the target platforms create
threads only through a proprietary API, and cannot suspend a thread from another. The interface therefore requires
only the creation, the detachment and the identifier of a thread; the emulation of `SuspendThread`, which the game's
transition thread needs (chapter 4), is built on top. The minimum stack of all threads is 8 MB, because of a single
function of the sprite generator and its 426 KB of local variables.

## A pocket Windows

On top of the system layer, the port emulates what the game expects from Win32, from DirectInput and from the Mac
port.

**Threads and time**: thread creation (including suspended), semaphores, reentrant critical sections, waits, clocks. A
detail shows the level of fidelity aimed for: the performance counter is stored high word first, as the Mac port did.

**Files and paths.** The game handles Windows-style paths, with a drive, backslashes and a current folder. The port
translates them, with a **virtual current folder** (the game can change it without touching the system's) and case
resolved component by component. The game believes it is installed in `C:\Rayman3\Rayman3.exe`; its data folder
corresponds to the folder chosen for the data, and its saves and options to the user's folder.

**Window and input.** Window messages, key states, conversion of keys to characters according to the host's keyboard
layout, and **DirectInput 8**: a keyboard, a mouse, one gamepad per host gamepad, with axis range and dead zone, and
constant force rendered by vibration. Keys are presented to the game in DirectInput's codes, the ones it expects.

**The classes of the Mac port.** The engine calls a few C++ classes from Zonic: a string class, the class of the Mac
game (settings, language), files, memory buffers, the display manager. They are rewritten in C.

**The libraries.** libpng and libjpeg are not decompiled: the port links to the real ones, with two small relays (a
function that disappeared from recent libpng, a libjpeg structure whose size changed). On the other hand, `rand` and
`srand` are **those of the CodeWarrior C library**, a linear generator with seed 1, rewritten in the port: the game
depends on the exact sequence of its draws, and the host's C library must not supply them.

**Startup.** The port's `main` does what the class of the Mac game did, then calls the game's `WinMain`. The window's
focus is reported to the game, and closing the window becomes the close message that the game's window procedure
expects.

### Faithful, except on purpose

The emulation reproduces the behaviors of Windows, including when they serve only to avoid a crash: releasing a null
semaphore returns "failure", like Windows, because the game does it on closing. It departs from the original **in a few
chosen and documented places**. One example: when a level file cannot be found, the original waits for the CD in an
endless loop; the port displays a message and stops. Another: the game opens its levels for reading and writing
without ever writing to them; the port falls back to read-only, for data installed on a protected medium.

## 64-bit: a catalog of errors

The 64-bit pass of wave 15 fixed everything the compiler could see. The rest was seen only by running, often under
AddressSanitizer, and almost always by playing. The previous chapters gave examples; here they are, sorted, because
this catalog holds for any port of 32-bit code from that era.

1. **Pointers in 32-bit integers.** The AI, sound event references and memory allocators chain addresses in 32-bit
   words. Remedy: pointer-sized types (`R3_uintptr_t`) and unions, which give back the same code in 32-bit.
2. **Hard-coded sizes.** A 68-byte copy (the collision set of a fist, chapter 7), a save element size of 24 bytes that
   is 48 in native (the file came out corrupted), a 116-byte copy into a structure of 128 (the heap was corrupted from
   startup). Remedy: `sizeof` and `offsetof`, with an assertion that checks in 32-bit that the value is indeed the
   original's.
3. **Partial views.** Home-made structures that describe only a few fields and skip the rest as unknown bytes: right in
   32-bit, wrong in 64. The sector, the cinematic, the touched point of a collision, the effect objects supplied more
   than ten of them, and the listing of 10 December still reported twenty-five to review. Remedy: the real structure.
4. **Generated globals that are too small**, for want of knowing their size in the register of globals: the table of
   static obstacles, defined with a single element instead of 76, let the second obstacle overwrite the neighboring
   array.
5. **Two names for one address.** In the original, two globals with different names sometimes shared an address (the
   first field of a structure, seen as a separate variable). In native, they are two distinct variables: the game's
   options were copied from a 4-byte global instead of the 36-byte structure.
6. **Constants that change size.** The "absent" material is `0xFFFFFFFF` in the data; compared with `(pointeur)-1`,
   which is sixteen Fs in 64-bit, it was never recognized.
7. **Misleading aliases.** Functions with identical PowerPC code were served by a single implementation, through a
   linker alias; in native, they access different structures. Thirteen accessors were rewritten with their real type.

Each of these fixes respected the rule of chapter 3: **the PowerPC assembly stays identical**. In 32-bit, the `sizeof`
equals the original constant, the union has the size of a word, the real structure has the same offsets as the partial
view. The reference code and the native code are the same source.

## Building

`tools/native/build.sh` builds everything: it generates the globals and the aliases, compiles `src/` and `port/`,
builds the loader and the shaders, and links. The backends are chosen by variables (`R3_SYS`, `R3_HOST`, `R3_RENDER`,
`R3_SOUND`, `R3_VIDEO`).

The build is done in `-O2` by default, with the safeguards of decompiled code (chapter 2): no assumption about types,
signed overflow defined, null pointer tests kept, no contraction of floating-point computations. Measured on the title
screen: about ten times less processor than in `-O0`, for an unchanged frame rate, since it is the game's limiters that
set it (chapter 4).

The settings specific to the port are in a file `Rayman3Port.ini`: full screen, frame rate limit, resolution, PC video
folder, choice of Mac or PC movies.

## The tools of the player who debugs

A port that is tuned by playing needs instruments. The project's log has accumulated many of them, all disabled by
default and controlled by environment variables:

- **get quickly where you need to be**: load a level directly (`R3_LEVEL`), teleport a character at a given frame, play
  a game through an **input script** ("at 12.5 s, press the jump key", "at frame 120, type a text");
- **follow the AI and the camera**: one line at each behavior change of each actor, the position and state of chosen
  characters at each tick, the reads and writes of fields by the scripts, the chosen design variables;
- **inspect the picture**: PNG captures at given frames, textures sent, draws near a point of the screen or of the
  world, draws seen from a mirror camera;
- **check memory**: the effects heap checked before and after each step, and the call stack on a fatal signal.

These tools live in the glue (`port/glue/`), outside the reference code, which knows nothing about them.

## Where the native game stands

As of the date of this draft, the first levels have been played, from the new game to Intro_15 and beyond, with saves
written and read back, the reloading of a game, the end-of-level movies. Ten levels from later in the game, loaded
directly, each run for 35 seconds without a crash. `docs/en/portage_natif.md` is clear about the limit of this test:
**Rayman stays motionless in it**, and the real game (enemies, mechanisms, cinematics) is not covered by it.

## What to remember

- Nothing talks to the system, except a backend chosen at build time; the game, for its part, believes it is talking to
  Windows.
- The port emulates Win32, DirectInput, Direct3D 8, usnd and QuickTime on top of thin interfaces.
- 64-bit errors come from pointers in integers, hard-coded sizes, partial views, globals that are wrongly sized or
  duplicated, constants and aliases; each is fixed without changing the PowerPC assembly.
- The port departs from the original in a few chosen places, and says so.

<a id="13-what-remains-open"></a>

# 13. What remains open

A book about a project in progress necessarily ends on a list. This one takes up what the documents in `docs/`
themselves say they do not know, or have not verified; it adds nothing to them. It is sorted by nature: what must be
confirmed by playing, what is not understood, what is not done, and what will come after stability.

## To be confirmed by playing

The port was fixed by playing the first levels. Several fixes were verified against the original on snapshots, but
their effect in game remains to be observed over time, and `docs/en/portage_natif.md` marks them "to be confirmed by
playing":

- ledge grabbing, since the fix of the AI's assignment operator;
- the digit score counter and the end-of-level score screen;
- a lum missed on Murfy's first pass, which should be catchable on the next one;
- the end of Intro_10, which requires steering Murfy at the right fork of its graph;
- the black bars and the counter during a cinematic of Intro_15, reported once, not reproduced since;
- cinematic voices too weak in the distance, reported once, not reproduced;
- the water reflection of Intro_15, limited to the objects marked for it: is this also the case in the original?
- the pausing of the musical theme when going to the menu, to be compared with the original.

More broadly, the test of the ten levels from later in the game leaves Rayman motionless. The enemies, the mechanisms
and the cinematics of the greater part of the game have not yet been played in the port.

## What is not understood

**In the code.** The signedness of the `char` type under CodeWarrior, for the cases the bench does not cover. The
last-bit differences between the host's math library and CodeWarrior's (about a hundred calls to `sin`, `cos`,
`atan2`, `pow`…): `docs/en/decompilation.md` notes as early as 4 December that a decision on the math library will be
needed to stay exact from one platform to another.

**In the data.** The exact role of several fields of the sound banks (flags, reals of fixed value); the destination of
the randomness of sound events (pitch, volume, or both); the sequence of the bytecode of themes with several parts;
the left-right order of stereo on Mac; the bank names passed by two AI procedures. In the saves, the bits that describe
the powers and the events seen, and the exact boundary between the environments, deduced from a table but not read in
the code.

**In usnd.** The exact condition for releasing a sound semaphore, and whether a new sound cuts the previous one on the
same channel: two usnd functions that have not been read in full.

**In the Mac port.** The role of the boolean received by the movie playback function, which lives in Zonic's library,
outside the executable.

## What is not done

**The loader.** Only one transition zone at a time; external pointers are restored without the range test of the
original unloading; the sizes in the type table are taken from the Mac for the PC data.

**The PC data.** Settled on 12 December: the game starts on a PC installation. The two texture archives per CD are
joined on the fly into a virtual archive (the "missing" lightmap was in it), the colors are the same as with the Mac
data, and the Bink movies replace the missing Mac movies (`docs/en/portage_natif.md`,
"PC data").

**Memory.** The original's large "binary" block may be less useful with the native loader: to be measured before
touching it. The overhead of the data in 64-bit has not been measured. The Metal driver's memory peak at each load is
unexplained.

**Rendering.** Not writing depth to memory at the end of a pass, to save bandwidth, requires knowing whether the pass
is the last of the frame on its target. For modest machines: internal rendering at reduced resolution, compressed
textures.

**Two globals for one address** remain duplicated: those of the microphones. A function that changed the character of a
microphone would dereference a null pointer.

**The videos.** Check on the original disc the damaged mp3 files of the copy used; build FFmpeg under the LGPL for a
distribution.

**The platforms.** The system layer has only a POSIX backend; Windows and the consoles whose threads go through a
proprietary API are announced in its header, not written. Rendering has only one real backend, Vulkan, proven under
MoltenVK.

## After stability: stay faithful, then offer more

The reference code will stay faithful to the original, bugs included. Improvements will be made **alongside it**,
behind options, and `docs/en/bugs_originaux.md` is written for that: it says, for each error of the original, what was
doubtless intended, and recalls that some errors are compensated for elsewhere.

The 2012 HD versions (PS3 and Xbox 360) were studied read-only, and nothing from Ubisoft enters the repository: the
documents describe the formulas and the organization of the data in their own words.

- **The picture.** `docs/en/shaders_hd.md` lists what a "remaster" mode would ask of the Vulkan renderer: an intermediate
  target whose depth can be read, antialiasing (SMAA, FXAA or MSAA, in place of the consoles' MLAA), dynamic cascaded
  shadows for the characters, bloom, soft particles, image corrections, anisotropic filtering, a free internal
  resolution.
- **Textures and movies.** The HD textures are the same on PS3 and Xbox 360, and the HD movies are in
  1280 × 720.
- **Sound.** The HD samples, of better definition, as an option and by substitution (chapter 10).
- **Names.** The HD levels keep the names of the models, behaviors and states; carried over to the Mac data, they
  already serve the debugging traces (chapter 6).

## The documents do not yet all speak with one voice

While this book was being assembled, a few points appeared where two sources of the project did not agree, or where a
header had aged faster than the documentation: the color order of 24-bit images, the number of theme programs, the
first word of a level's header, the opening of `docs/en/portage_natif.md`, the "null today" backends of
`port/glue/d3d8.c` and `docs/en/son_usnd.md`, the name of the engine's "in game" mode in `src/main/main.c`. They were
settled in `docs/` on 12 December, by going back to the data or the code for each; it is there, and not here, that the
answer must be read.

## The last word

We began this book with an executable from 2004 and a question: can it be rewritten without losing anything? The
project's answer lies in a method more than in a result. Read the assembly, write C that can be read, and never take
that C at its word: compare it with the original, to the bit, first on randomly drawn inputs, then on states taken in
game, then on constructed states, and finally by playing. When the C does something other than the original, it is the
C that is wrong, even when the original seems to have a bug; and when the original has a bug, it is kept, and it is
written down.
