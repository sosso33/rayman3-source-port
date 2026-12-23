<h1 class="part" id="partie-ii">Part II — The engine</h1>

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
