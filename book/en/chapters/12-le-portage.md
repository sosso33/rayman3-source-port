<h1 class="part" id="partie-iv">Part IV — The port, and what comes next</h1>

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
