# Lesson 8 — Scripted input and captures

*[Version française](../08-entrees-captures.md)*

## Goal

Drive the game without a keyboard through an input script (`R3_INPUT_SCRIPT`), photograph precise frames
(`R3_RENDER_CAPTURE`), and open a given page of the menu, understanding why the same script does not lead to the same
place depending on the contents of the user folder.

## Read

* `docs/en/portage_natif.md`, the entry "Scripted input" of "First games played" (three lines: the syntax).
* `port/host/sdl3/r3_host_sdl3.c`: `r3h_vScriptLoad` (reading the script) and `r3h_vScriptStep` (applying it, once per
  event pump).
* `port/glue/d3d8.c`: `r3d_vCapture`.
* `docs/en/decompilation.md`, "Bench on real game states", the paragraph "Keys (the game's Options > Keyboard page)": the
  keys of the game (jump C, strike Space, menu Escape).

## The syntax

One command per line, `#` for a comment:

```
T down KEY           presses
T up KEY             releases
T press KEY [D]      presses then releases after D seconds (0.1 s by default)
T text STRING        types a string (capitals through Shift)
T focus out|in       loss and return of focus, like Cmd-Tab
T quit               closing of the window: clean end of the game
```

`T` is a time in seconds since launch, in frames if suffixed with `f` (`120f`), or relative to the previous line if it
starts with `+` (`+0.5`). The keys carry their SDL name (`Escape`, `Down`, `Return`, `Space`…), a character (`c`), or a
DIK code in hexadecimal (`0x2E`). The script exists only in the SDL3 backend: it replaces the host's keyboard, the game
sees ordinary DirectInput keys.

## Run

Write `$T/menu.txt`:

```
# lesson 08: title screen, then main menu
15 press Escape
+5 press Down
+3 press Up
45 quit
```

and run, capturing frames 600, 1200, 1800 and 2400 of the game:

```
mkdir -p $T/cap8
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 55 $T/l08.log \
    R3_NO_VIDEO=1 R3_INPUT_SCRIPT=$T/menu.txt R3_RENDER_CAPTURE=600,1200,1800,2400 R3_RENDER_CAPTURE_DIR=$T/cap8
cat $T/l08.log
```

```
done
2026-12-12 01:06:51.359 r3[47078:3956264] [script] /tmp/r3tuto/menu.txt: 7 events
[vulkan] Apple M3 (API 1.1.357), offscreen
[loader] big-endian (Mac) data (byte order detected on fix)
[pack] replacement textures: none
level checksum doesn't match with fix checksum !!!
[d3d] frame 600 captured: /tmp/r3tuto/cap8/image_00600.png
2026-12-12 01:07:06.385 r3[47078:3956264] [script] 15.03 s, frame 655: down 0x01
2026-12-12 01:07:06.468 r3[47078:3956264] [script] 15.11 s, frame 658: up 0x01
2026-12-12 01:07:11.363 r3[47078:3956264] [script] 20.00 s, frame 947: down 0xD0
2026-12-12 01:07:11.464 r3[47078:3956264] [script] 20.11 s, frame 953: up 0xD0
2026-12-12 01:07:14.365 r3[47078:3956264] [script] 23.01 s, frame 1127: down 0xC8
2026-12-12 01:07:14.465 r3[47078:3956264] [script] 23.11 s, frame 1133: up 0xC8
[d3d] frame 1200 captured: /tmp/r3tuto/cap8/image_01200.png
[d3d] frame 1800 captured: /tmp/r3tuto/cap8/image_01800.png
2026-12-12 01:07:36.365 r3[47078:3956264] [script] 45.01 s, frame 2241: quit 0x00
```

To read, in order:

* `done` and not "stopped after 55 s": the `quit` closed the game cleanly, before the time limit. It is the only way to
  get the reports written at closing time (`R3_RENDER_STATS`, `R3_SOUND_STATS`…), since `run.sh` kills the process
  otherwise;
* `7 événements` (7 events): a `press` makes two of them (press, release), plus the `quit`;
* `down 0x01`: `Escape` is the DIK key `0x01`; `Down` is `0xD0`, `Up` `0xC8`, `Return` `0x1C`;
* frame 2400 was not captured: the game closed before.

**Two frame counters, again.** The `image 655` of the `[script]` lines counts the event **pumps** of the SDL3 backend;
the `image 1200` of the `[d3d]` lines counts the `Present` calls of the game, the counter of `R3_RENDER_CAPTURE`. They do
not coincide; that is why the script is written in seconds here. The `[script]` lines go through `SDL_Log`, hence the
timestamp.

Open `$T/cap8/image_00600.png`: the title screen, "Press the ESCAPE button". Then `image_01200.png`: the main menu, with
**New** highlighted (the `Down` then the `Up` bring you back to it) and, below, **Continue**, **Options**, **Album**,
**Quit the game**.

## Change

Write `$T/options.txt` to open the options page: two steps down from **New**, then Return.

```
# lesson 08, exercise: open the options page
15 press Escape
+5 press Down
+2 press Down
+2 press Return
40 quit
```

```
mkdir -p $T/cap8b
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 50 $T/l08b.log \
    R3_NO_VIDEO=1 R3_INPUT_SCRIPT=$T/options.txt R3_RENDER_CAPTURE=1200,1800 R3_RENDER_CAPTURE_DIR=$T/cap8b
```

## Verify

The log shows the expected keys (`down 0x01`, twice `down 0xD0`, `down 0x1C`), and `$T/cap8b/image_01800.png` shows… the
**Album** page, not the options.

Look again at the main menu in frame 1200 of the first launch: **Continue** is dark blue, the other entries are light.
Continue is **disabled**: there is no save, since your `R3_USER_DIR` contains none. The cursor skips it. From New, one
step down therefore leads directly to Options, and two steps to Album.

Correct the script (a single `+5 press Down`, then `+2 press Return`) and run again:

```
[script] 15.01 s, frame 743: down 0x01
[script] 15.11 s, frame 749: up 0x01
[script] 20.01 s, frame 992: down 0xD0
[script] 20.12 s, frame 996: up 0xD0
[script] 22.01 s, frame 1082: down 0x1C
[script] 22.11 s, frame 1088: up 0x1C
[d3d] frame 1800 captured: /tmp/r3tuto/cap8c/image_01800.png
```

(timestamps removed). Frame 1800 shows the **Options** page: Keyboard / Gamepad, Audio, Save Options, Video.

The lesson goes beyond the menu: **an input script is reproducible only with the same user folder.** With a save,
Continue becomes active, and the same script opens another page. For a test that someone else must be able to replay, give
the contents of the user folder with the script, and start from a new folder or from a copy: never from the folder where
someone is playing (`build/play_user`) nor from a reference save (`*.sav`).

Times in seconds also have their limit: if the machine is heavily loaded, the title screen may arrive after 15 s, and the
`Escape` may fall during loading. Always check the result with a capture, not with the exit code.

## Undo

Nothing has changed in the repository:

```
git status --short
ls -A $T/user
```

The user folder contains only `Preferences`, the settings created on the first launch: navigating the menu writes
nothing. No save has appeared. The scripts and the PNGs stay in `$T`.
