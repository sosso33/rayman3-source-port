# 2. Startup and frame loop

*[Version française](../02-demarrage-et-trame.md)*

← [Contents](README.md) · previous: [The original](01-l-original.md) · next: [The data](03-les-donnees.md)

---

## In brief

On Mac, the game does not start with its own code. A C++ class of the Mac port prepares the application, then calls
the engine's Windows entry point, as if the game were running under Windows. The native port does the same: a small
"glue" prepares the window, then calls that same entry point, as the decompilation has reconstructed it.

The engine then lives in a simple loop. It chooses an **initialization** according to its mode (first opening, start
of a game, level change, resuming after Rayman's death), then runs **engine frames** one after another until the end
of the step, then **deinitializes**, and starts again until the player quits.

An engine frame does the following, in order: advance the world (main character, object hierarchy, cameras, animated
textures), execute the pending orders of the artificial intelligence, swap the images on screen, advance the clock,
draw each player's view and then the overlaid objects, read the inputs. Finally it waits, if needed, for the rest of
its minimum duration.

The pace is not set by the power of the machine. In the original, two limiters hold it: a cap on frames per second,
and above all an "adaptive" synchronization which, at the slightest slowdown, locks for more than a second onto a
little more than half the screen's refresh rate. The port has kept the cap and added its own; the adaptive
synchronization, which made the frame rate drop needlessly, is now only an option, disabled by default.

## In detail

### From `main` to `WinMain`

The Mac port called `WinMain` from its C++ class `CMacGame`. In the native port, `main`, in `port/glue/r3_glue.c`,
plays that role: it does what `CMacGame` did before calling `WinMain` (`docs/en/portage_natif.md`,
"Port layer", Window and inputs). The header of this file gives the order followed:

1. host window, drawing semaphore, fields of `EngMain_g_stMainInfo`;
2. `fn_v_EngMain_GlobalInitBeforeCreateFrame`: modules, current folder, engine;
3. `fn_b_WinMain_CreateEngineView`: display device and render window;
4. `fn_v_EngMain_MainLoop`, until exit.

The same header notes an "À FAIRE" (to do): compare this order with `CMacGame::Run`, not decompiled.

Before this startup, the port reads its own options (`docs/en/portage_natif.md`, "Port layer"): `--help`
summarizes folders and settings then exits; `--set Clé=Valeur` overrides a setting of `Rayman3Port.ini` for this
launch only. This file is created at the first launch with all its keys commented out, and the port never touches it
again afterwards. On PS Vita, the same code starts on top of another host (`port/host/vita/r3_host_vita.c`): 960 × 544
screen, 16-bit textures, controls presented as a gamepad (chapter 10).

`WinMain` (0x17bce0, `src/main/main_v16.c`, wave 16) handles, according to its comment:

* the window texts according to the language, **fixed to "English"** in this version: the other branches are dead;
* the drawing semaphore;
* the single instance, through `hPrevInstance` or through an already existing mutex named "Rayman3" (returns −1);
* the "-cc" option, which makes it quit (returns 0);
* the initializations, the window, the main loop and the releases;
* the screen saver turned off and the cursor hidden during the game.

`fn_v_EngMain_MainInit` (0x17a8c0) is empty in this version (same file).
`fn_v_EngMain_GlobalInitBeforeCreateFrame` (0x17a990, `src/main/main.c`) takes the error identifiers of the Erm and
Mmg modules, sets the current folder to the application's (path up to the last ":", the Mac path separator),
initializes the engine, and computes the minimum duration of an engine frame from `GAM_g_ulFrameRateLimit`.

Running the native executable through this startup revealed several differences specific to the native build, since
fixed (`git log`, commits `9d21260`, `cfeb76b`, `32056f2`):

* `EngMain_tdstMainInfo.szCommandLine` is 256 bytes, not 1: the `strcpy` in `WinMain` overflowed (reported by
  AddressSanitizer);
* the allocation of a render window by GLD was written with its 32-bit size (116 bytes), whereas the attributes take
  128 bytes in the native build: heap corruption at startup;
* on closing, the game sets the drawing semaphore back to NULL then releases it: `ReleaseSemaphore(NULL)` returns
  "failure", like Windows, instead of crashing (`docs/en/portage_natif.md`, "First games played").

### The main loop

`fn_v_EngMain_MainLoop` (0x17a6a0, `src/main/main.c`):

```
while neither exit nor the end of the game is requested:
    fn_vChooseTheGoodInit()                  an initialization according to the engine mode
    repeat:
        if exit is requested: "quit" mode, end of the step
        otherwise: end of the step? (fn_bEndOfOneStep)
        display device and drawing semaphore read again
        window messages processed, events tested
        if the engine is not paused: fn_vOneTrame()
    fn_vChooseTheGoodDesInit()               the matching deinitialization
```

`fn_vChooseTheGoodInit` (0x15ed60, `src/gam/gam_level.c`) chooses according to `eEngineMode`: first initialization
(`fn_vFirstInitEngine`), start of a game, level change, resuming after death. The "restart" mode goes back through the
first initialization. The initialization of a level (0x1a2d30) loads the level, the textures, the objects, the
cameras, the inputs and the geometry; its end (0x1a2980) handles the requested save, the sounds, the "always"
characters, the families and the hierarchy (comments in `src/gam/gam_level.c`).

At each initialization, two function pointers are set: the engine loop (`GAM_g_p_fnEngineLoop`) receives
`fn_vEngine`, and the display loop (`GAM_g_p_fnDisplayLoop`) receives `fn_vDisplayAll`, or an empty function if the
engine is paused (`src/gam/gam_level.c`).

A level change goes through `GAM_fn_vAskToChangeLevel` (0x1973c0, `src/gam/gam_engine_loop.c`). A request of the form
"level$submap[$position]" within the current level only moves the main character (and the cameras) to the position of
the submap.

### An engine frame

`fn_vOneTrame` (0x15e950, `src/main/main.c`):

```mermaid
flowchart TD
    A[start: time read] --> B[GAM_g_p_fnEngineLoop = fn_vEngine]
    B --> C[AI_vBatchProccessOrder: AI orders]
    C --> D{player dead?}
    D -- no --> E[immediate fade, buffer swap with sync]
    D -- yes --> F
    E --> F[engine clock, shadow counter, clear]
    F --> G[GAM_g_p_fnDisplayLoop for each player window]
    G --> H[fixed window: overlaid objects, fn_vDisplayFix]
    H --> I[GAM_g_p_fnReadInputLoop: inputs]
    I --> J[wait for the rest of the minimum duration]
    J --> K[slow frame of a level change reported to the port]
```

A few points of this code are worth noting:

* the **order**: the world advances, then the previous frame is presented, then the new one is drawn, then the inputs
  are read. The inputs read at the end of an engine frame are therefore used by the next one;
* the player windows can be drawn in an order given by a table (`GAM_g_a_ucViewportDisplayOrder`), otherwise in the
  order of the players; split screen exists in the code (chapter 12: it is one of the capture steps never played);
* an engine frame that exceeds its maximum duration **in game** (mode 9) is reported to the Mac port (`R3_IdxSetMode`,
  "slow frame" mode); this signal disappears at the first normal engine frame. The exact role of this mode on the
  IndirectX side is not described in the sources read;
* in the native build, `fn_vDisplayFix` is enclosed by `R3_FIX2D_BEGIN/END`: the 2D and the overlaid objects, almost
  all drawn in this pass, keep their 4:3 composition at the center of a wide screen (chapter 7);
* measurement points of the profiler (`R3_PROF_BEGIN/END`, `src/platform/r3_port.h`) divide the engine frame into
  zones; they are empty outside the native build, and the PowerPC assembly is unchanged (`docs/en/portage_natif.md`,
  "Built-in profiler").

`fn_vEngine` (0x1ad110, `src/gam/gam_engine_loop.c`) advances the main character, the dynamic hierarchy, the cameras
and the animated textures; when paused, only the camera imposed by a cutscene is repositioned. The sound is
synchronized at the start of `fn_vEngine` by `SND_fn_vSynchroSound` (`docs/en/son_usnd.md`, "Null backend: choices"), which
sets the lifetime of a voice in the silent backend (chapter 9).

### The frame rate limiters

Two mechanisms of the game set the frame rate of the original, according to `docs/en/portage_natif.md`
("Optimization of the native build", "Performance, high resolution and risks for the rest of the game" and "adaptive synchronization"):

* **`FrameRateLimit`** of the main loop: the minimum duration of an engine frame, waited for by `Sleep` at the end of
  `fn_vOneTrame`; in the native build, a key of `Rayman3Port.ini` (60 by default, 0 for no limit);
* above all the **adaptive synchronization** of `GLI_DRV_vFlipDeviceWithSyncro`. It waits by spinning and locks onto
  half the display refresh rate plus 20%, that is 36 frames per second at 60 Hz, as soon as one of the last 59 frames
  has been slow (the function keeps their rates).

**The adaptive synchronization has been disabled by default since 2026-12-13.** While playing Intro_17, regular frame
rate drops were reported: a single frame longer than about 20 ms holds the game down to 36 frames per second during
the following 59, that is about 1.6 s. With `AdaptiveSync=0`, the wait is skipped (under `R3_NATIVE`, PowerPC assembly
unchanged) and the frame rate is held by `MaxFPS` and vertical synchronization; `AdaptiveSync=1` restores the original
behavior. Measured in the same level, 45 s, alternating: 542 frames of at least 25 ms with it, 3 without
(`docs/en/portage_natif.md`, "adaptive synchronization").

The port's fake Direct3D always announces 60 Hz; `R3_REFRESH_HZ` changes this value, for measurement only: the game
logic is not made for very high frame rates (same document, "Performance, high resolution and risks for the rest of the game").

The port adds a third limiter, its own: `MaxFPS` in `Rayman3Port.ini` (section `Rayman3`), or the variable
`R3_MAX_FPS`, **60 by default**, 0 for no limit. It is applied at the end of each frame, in `Present`
(`port/glue/d3d8.c`), with the monotonic clock of the system layer. Measured: 30.0 frames per second with
`R3_MAX_FPS=30` (`docs/en/portage_natif.md`, "Frames per second limit"). `MaxFPS=0` lifts only this limit: the game
keeps `FrameRateLimit`. `ShowFPS=1` displays the frame rate in the window title.

**Precise wake-ups.** On macOS, a 14 ms sleep lasted about 2 ms too long, hence 54 frames per second instead of 60.
The game thread now takes the system's "real-time" policy (`R3SYS_ThreadSetFramePacing`), and `MaxFPS` sleeps until
0.3 ms before the deadline then waits actively. Measured in Wood_10 at 3024×1964: median frame duration
18.3 → 16.65 ms, 2,995 frames out of 3,000 under 17.5 ms (`docs/en/portage_natif.md`, "Built-in profiler",
"Frame rate fixed", 2026-12-13).

### The active wait made passive

`GLI_DRV_vFlipDeviceWithSyncro` reads the performance counter over and over in a loop. Rather than changing the game
code, the port changed the counter: `QueryPerformanceCounter` (`port/win32_sync.c`) recognizes a series of closely
spaced reads (16 in a row less than 50 µs apart) and sleeps 250 µs before each of the following ones. This loop is now
only run with `AdaptiveSync=1`. The wait overshoots its deadline by at most about 0.3 ms; an isolated read is never
delayed; `R3_BUSY_WAIT=1` makes the wait active again. Measured in Wood_10 (13 s, machine otherwise loaded):
3.28 → 1.64 s of processor time, that is 25 → 13% of a core (`docs/en/portage_natif.md`, "Performance, high resolution and risks for the rest of the game", lead 4, done on
2026-12-11).

### What compilation speed changes, and what it does not change

The native build now uses `-O2` by default. Measured on the title screen: the work of the engine and the display goes
from about 613 to 62 samples over 10 s, that is about ten times less processor time. **The frame rate does not
change**: it is set by the limiters (`docs/en/portage_natif.md`, "Optimization of the native build"). On a MacBook
Air M3, the processor (engine and Direct3D translation) stays under about 1.3 ms per frame whatever the resolution
(same document, "Performance, high resolution and risks for the rest of the game").

On PS Vita, on the contrary, the processor sets the frame rate. The build there uses `-O3`, and a **render thread**
executes in parallel the draws that the game records, at most one frame ahead. With this thread and the fixes that
followed, the median duration of a frame of the same passage of Wood_10 went down from 23.1 to 16.4 ms at the last
reading of 2026-12-14 ("test18", 1,114 frames out of 1,200 under 17.5 ms; `docs/en/portage_natif.md`, "render thread";
chapter 8).

### Threads and synchronization

The game creates Win32 threads and semaphores. The port emulates them in `port/win32_sync.c`, on top of the system
layer `port/sys/r3_sys.h`, which alone calls pthreads (`docs/en/portage_natif.md`, "Port layer"):

* `CreateThread`, including threads created suspended; semaphores, including the drawing one; reentrant critical
  sections; `WaitForSingleObject`, `Sleep`; `timeGetTime` and the performance counter, stored high word first like the
  Mac port;
* minimum thread stack: **8 MB**, because of the 426 KB of local variables of `GLI_vSendEITToSpriteGenerator`; 1 MB on
  PS Vita (`docs/en/portage_natif.md`, "Vita port").

Closing the window becomes a `WM_CLOSE` passed to the game's procedure; focus is carried over at each `PeekMessageA`
(same section).

### Going directly to a level

The original accepts a `-level:` option, but the Mac port does not fill in the command line: it remains without effect
(`docs/en/decompilation.md`, "Bench on real game states"; `docs/en/portage_natif.md`). The native port adds `R3_LEVEL`:
once the first level (menumap) has been in game for 200 engine frames, the glue requests the level change as a script
would, through `GAM_fn_vAskToChangeLevel`, only once; nothing changes in `src/` (`docs/en/portage_natif.md`,
"Tool: direct loading of a level"). With `R3_BENCH=N`, which makes the game quit after N frames while writing the
profiler's summary, the same passage is replayed to compare two builds (same document, "Smoothness on Vita, first pass").

If a level cannot be found, the original waits for the CD in an endless loop (`MNC_fn_hOpenAreaFile`;
`fn_TestTheCDLabel` only rereads `Ubi.ini`). The native build displays a message, then stops
(`R3_vFatalMissingDataFile`, `port/win32_window.c`; same document, "Level not found").

## Where it lives

| | |
|---|---|
| startup on the port side | `port/glue/r3_glue.c` (`main`, focus, closing, `R3_LEVEL`) |
| startup on the game side | `src/main/main_v16.c` (`WinMain`, window creation), `src/main/main.c` (main loop, engine frame, messages, focus), `src/main/init.c` |
| the engine's initializations and modes | `src/gam/gam_level.c`, `src/gam/gam_firstinit.c`, `src/gam/gam_engine.c`, `src/gam/gam_load.c` |
| the engine frame | `src/gam/gam_engine_loop.c` (`fn_vEngine`, `GAM_fn_vAskToChangeLevel`) |
| display synchronization | `src/gld/gld.c`, `src/gli/gli_v8.c` (`GLI_DRV_vFlipDeviceWithSyncro`) |
| threads, time, passive waiting | `port/win32_sync.c`, `port/sys/r3_sys.h`, `port/sys/posix/r3_sys_posix.c`, `port/sys/vita/r3_sys_vita.c` |
| the profiler and the benchmark | `port/r3_prof.c`, `port/r3_prof.h` (`R3_PROF`, `R3_BENCH`) |
| the port's frame limit, `AdaptiveSync` | `port/glue/d3d8.c` (`Present`, `R3_bAdaptiveSync`); settings of `Rayman3Port.ini`: `port/win32_config.c` |
| the findings | `docs/en/portage_natif.md` ("Port layer", "First games played", "Performance, high resolution and risks for the rest of the game", "adaptive synchronization", "Built-in profiler", "render thread") |

## What is not established

* **The startup order of `CMacGame::Run`** has not been compared with that of the glue (`port/glue/r3_glue.c`,
  "À FAIRE").
* **The names of several engine modes** remain "assumed": 2 (stop, set when exit is requested; `src/main/main.c` names
  it "quit" and "stopped", same value and same meaning), 3 (start of a game), 6 (end of level), 8 (Rayman dead), 10
  (restart). Mode 9 is established: "in game", set by `fn_vChooseTheGoodInit` at the end of each initialization;
  `src/main/main.c`, which called it "level change", was corrected on 2026-12-12 (macro name only). The level change is
  mode 5 (`fn_vInitLevelLoop`).
* **IndirectX's "slow frame" mode** (`R3_IdxSetMode`): its effect on the Mac port side is not described in the sources
  read.
* **The logic at high frame rates.** Unlimited measurements serve for measuring; the project notes that the game logic
  "is not made for these frame rates" (`docs/en/portage_natif.md`, "Performance, high resolution and risks for the rest of the game") without having established what would
  break. `docs/en/plan_ameliorations.md` §3 and §4.6 plans to measure it, or to interpolate only the rendering: under
  study.
* **Split screen** exists in the loop (order of the player windows) but has never been reached in a capture
  (`docs/en/plan_capture.md`, step M18, "assumed").
