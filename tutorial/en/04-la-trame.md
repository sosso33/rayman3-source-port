# Lesson 4 — The engine frame and the R3_* traces

*[Version française](../04-la-trame.md)*

## Goal

Know what happens in an engine frame and in which order, where the port's glue can observe the game without changing it,
and add a trace of your own, enabled by an environment variable.

## Read

* `src/main/main.c`: `fn_v_EngMain_MainLoop` (address `0x17a6a0`), then `fn_vOneTrame` (`0x15e950`). Two pages in all.
* `port/win32_window.c`: `PeekMessageA`, fifteen lines: the game believes it is pumping Windows messages.
* `port/glue/r3_glue.c`: `R3GLUE_vSyncHostState`, and the function that precedes it, `r3glue_vDebugLevel`
  (`R3_LEVEL`).
* `src/gam/gam_engine_struct.h`: the first fields of `tdstEngineStructure` (`eEngineMode`, `ulTrameNumber`,
  `szLevelName`). The whole structure is `GAM_g_stEngineStructure`.

## The loop and the engine frame

`fn_v_EngMain_MainLoop` runs until the end of the game. For each **stage** (a loaded level), it does an initialization
(`fn_vChooseTheGoodInit`), then, as long as the stage is not finished:

1. `MAIN_fn_vTreatWindowsMessages`: the game pumps its messages. In native, this ends up in `PeekMessageA`, which pumps
   the host's events (SDL) then calls **`R3GLUE_vSyncHostState`**;
2. if the engine is not paused, **`fn_vOneTrame`**.

`fn_vOneTrame`, in order:

| step | call | role |
|---|---|---|
| engine | `GAM_g_p_fnEngineLoop(0)` | pointer to `fn_vEngine` in game: AI, mechanics, collisions, cameras |
| AI orders | `AI_vBatchProccessOrder` | the deferred orders of the AI |
| swap | `GLD_bFlipDeviceWithSynchro` | presents the **previous** frame (Direct3D `Present`) |
| clock | `fn_vActualizeEngineClock` | `ulTrameNumber++`, duration of the engine frame |
| display | `GAM_g_p_fnDisplayLoop(viewport)` | once per player window |
| overlays | `fn_vDisplayFix` | what is displayed on top (interface) |
| input | `GAM_g_p_fnReadInputLoop` | reading the input for the next engine frame |
| wait | `Sleep` | the rest of the minimum duration, if `FrameRateLimit` is set |

Two consequences to remember. The **input** is read at the end of the engine frame: a key takes effect in the next one.
And `R3GLUE_vSyncHostState` runs **between two engine frames**, outside the engine: this is the place where the glue can
read the state of the game, and even request a level change as a script would, without touching `src/`. This is what
`R3_LEVEL` does: after 200 engine frames of the first level in game, `r3glue_vDebugLevel` calls
`GAM_fn_vAskToChangeLevel` once.

The engine frame number, `ulTrameNumber`, restarts from 0 at each level load (`fn_vInitDeadLoop`,
`src/gam/gam_level.c`), and is incremented in `fn_vActualizeEngineClock` (`src/ai_engine/clock_v7.c`).

## Run

The existing debugging traces live in `port/glue/` and are switched on only by a variable:

```
grep -rhoE 'getenv\("R3_[A-Z_0-9]*"\)' port src | sort -u | wc -l
```

```
      82
```

Eighty-two variables. The one for this lesson: `R3_DEBUG_WHERE=perso,…` (`port/glue/r3_hudtrace.c`) writes the position
of the named characters every 100 engine frames. The player's character is called `Rayman`.

## Change

Add your trace at the end of `R3GLUE_vSyncHostState` (`port/glue/r3_glue.c`):

```c
    {   /* tutorial, lesson 04: one line every 300 engine frames */
        static ubiU32 ulLast = 0xffffffffu;
        ubiU32 ulT = GAM_g_stEngineStructure.ulTrameNumber;
        if (getenv("R3_TUTO_TRAME") && ulT != ulLast && ulT % 300 == 0) {
            ulLast = ulT;
            printf("[tuto] trame %u niveau %s mode %u\n", (unsigned)ulT, GAM_g_stEngineStructure.szLevelName,
                   (unsigned)GAM_g_stEngineStructure.eEngineMode);
        }
    }
```

Three choices in these eight lines:

* **the environment variable**: without it, nothing changes in an ordinary launch; this is the rule for all the `R3_*`
  traces;
* **`ulLast`**: `R3GLUE_vSyncHostState` is called at each pump, so possibly several times per engine frame; without this
  guard, an engine frame that is a multiple of 300 would be written several times;
* **the glue and not `src/`**: the trace reads the state of the game from outside. The bench does not compile `port/`, it
  cannot be affected.

`getenv` and `printf` are already declared in this file. Rebuild and run for 60 seconds, asking for the second level of
the game, `Intro_15`:

```
tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 60 $T/l04.log \
    R3_NO_VIDEO=1 R3_TUTO_TRAME=1 R3_LEVEL=Intro_15 R3_DEBUG_WHERE=Rayman
head -16 $T/l04.log
```

## Verify

```
[vulkan] Apple M3 (API 1.1.357), offscreen
[tuto] trame 0 niveau  mode 1
[loader] big-endian (Mac) data (byte order detected on fix)
[pack] replacement textures: none
level checksum doesn't match with fix checksum !!!
[hud] t100 where Rayman (16.81 131.12 -2.91)
[R3_LEVEL] menumap -> Intro_15 (frame 200)
level checksum doesn't match with fix checksum !!!
[hud] t100 where Rayman (-97.59 75.09 -7.97)
[hud] t200 where Rayman (-97.59 75.09 -7.97)
[hud] t300 where Rayman (-97.59 75.09 -7.97)
[tuto] trame 300 niveau Intro_15 mode 9
[hud] t400 where Rayman (-97.59 75.09 -7.97)
[hud] t500 where Rayman (-97.59 75.09 -7.97)
[hud] t600 where Rayman (-97.59 75.09 -7.97)
[tuto] trame 600 niveau Intro_15 mode 9
[hud] t700 where Rayman (-97.59 75.09 -7.97)
```

Read it line by line, it is the whole lesson:

* `[tuto] trame 0 niveau  mode 1` (trame = engine frame, niveau = level): your trace runs **before** the first load. The
  level name is empty, the mode is 1. The glue sees the game from the first pump;
* `[hud] t100 where Rayman (16.81 …)`: in `menumap`, the title screen, there is a character `Rayman`;
* `[R3_LEVEL] menumap -> Intro_15 (frame 200)`: the level change request, at engine frame 200;
* the second `level checksum…`: the loading of `Intro_15` (the same bug of the original as in lesson 0);
* `[hud] t100` **again**: the engine frame counter restarted from 0 at load time;
* `[tuto] trame 300 … mode 9`, then every 300 engine frames: in game, the mode is 9.

This 9 is a good occasion to be wary of names. `src/main/main.c` calls it `MAIN_C_ucEngineModeChangeLevel`;
`port/glue/r3_glue.c` calls it `R3GLUE_C_ucEngineModePlaying`, and `src/gam/gam_engine_struct.h` says "9 : changement de
niveau, supposé" (9: level change, assumed). Your trace settles it: it is the value throughout the game. The code is
verified; the names, however, are sometimes hypotheses (lesson 2).

Further on in the log, without any input, Rayman moves once (`t1700 where Rayman (-95.90 56.43 -9.09)`): the start of
`Intro_15` is a cutscene that moves him. To control him, you need input (lesson 8).

## Undo

```
git checkout -- port/glue/r3_glue.c
git status --short
tools/native/build.sh $T/build
```

The rebuild is not optional. Without it, `$T/build/r3` keeps your trace, and the next lesson that launches the game runs
on an executable that corresponds to no file of the repository. Since your trace depends on `R3_TUTO_TRAME`, you would
not even see it.
