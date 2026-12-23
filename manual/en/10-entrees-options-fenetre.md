# 10. Input, options and window

*[Version française](../10-entrees-options-fenetre.md)*

← [Contents](README.md) · previous: [Sound](09-le-son.md) · next: [The port](11-le-portage.md)

---

## In short

The game does not think in keys, but in **actions**: "jump", "hit", "aim". Each action is described, in the game's data,
by a short sequence of **keywords** that say which keys or buttons trigger it, and how (press, hold, combination). The
input module reads the state of the devices at each tick and computes the state of each action; the AI looks only at the
actions.

On Windows, these devices are read by DirectInput 8; on Mac, IndirectX imitated it. The native port in turn imitates
DirectInput 8 for the game, and serves it through a **host** interface that has two backends: SDL3 on computers (a
keyboard, a mouse, one gamepad per connected gamepad, and vibration for force feedback), and a PS Vita backend, which
presents the console's controls as a gamepad.

The **window** is, for the game, a Windows window: the game sends it messages, reads the state of the keys, hides the
cursor. The port emulates these Windows functions on top of SDL3. It adds a real modern **full screen**: the game keeps
drawing at its own resolution, and the picture is scaled to the screen, with proportions kept.

The player's **options** (volumes, details, vibration…) are stored in the save. The settings specific to the machine
(resolution, full screen, frame limit) were in the emulated registry on Mac or in `Ubi.ini` on PC; the port reads them
from an `.ini` file of its own, created at the first launch with all its values commented. A data pack can add its own
choices to it, without ever replacing the player's.

## In detail

### The actions and their keywords

`src/ipt/ipt.h`: an action ("entry element") describes its condition by a sequence of 12-byte keywords; the first is a
keyword code (0xF001 + n, on 16 signed bits), the following ones its parameters (key, button, action…). The layout
follows the templates, with one difference: `lState` is **signed** in the code (compared with 0, −1, 1), unsigned in the
template (`docs/en/decompilation.md`, "Structures").

The input structure of the fix, `IPT_tdstInput`, is 0x1adc bytes (6,876) in the file, but was only 5,848 in the C
header: the fix copied 6,876 of them into a global that was too small, an overflow in the native port, fixed in wave 17
(`docs/en/portage_natif.md`, "Native loader" and wave 17).

The action names are in `fix.lvl`: for example, the jump key is C (DIK 0x2E, `Key_Sauter`), and the tutorial at the
start of Intro_15 shows the jump help without blocking Rayman (`docs/en/portage_natif.md`, "Glide", fixed on
2026-12-12). The original's Options > Keyboard page gives: jump C (held in the air: glide), hit Space (held: charged
punch), aim Ctrl, look X, roll W, menu Esc (`docs/en/decompilation.md`, "Bench on real game states").

A few keyword types (sequences, key released, negation, action validated) do not seem to be used by any entry of
`fix.lvl`: "evaluated at each tick if they existed, never captured" (`docs/en/plan_capture.md`, I-IPT, "assumed"). Typing
"reverse" on the keyboard in game triggers a function (step M08, "established").

Bugs of the original (`docs/en/bugs_originaux.md` §1):

* `IPT_fn_vActualizeHistoric` (0x13a400): the button loop reads 63 masks from a table that has only 32; the button code
  table, on the other hand, has 76 entries and reading it stays in bounds. The independent audit of 2026-12-08 corrected
  this count (76, not 44) (`docs/en/decompilation.md`);
* `IPT_fn_vInitDevices` (0x1400a0) also clears the byte of a 20th slot, which is in fact the first key counter;
* `INO_fn_wRealReadJoystick` (0x134c30) stores only the X and Y axes of the gamepad, whereas the camera AI reads two
  other axes at each frame: on Mac, **the right stick does not turn the camera**. The port also stores Z, Rx, Ry and Rz,
  under `R3_NATIVE`: one of the rare bugs fixed in the native port.

`IPT_fn_vResetInputEntry` had an inverted callback condition in the C, found in wave 4 (`docs/en/decompilation.md`).

### Reading the devices

The INO module reads gamepads at a low level and keeps the history of states (`src/ino/ino.h`, layouts from the code's
accesses). It also carries the force feedback (`ino_ffb.c`) and a "monkey" debugging mode (`ino_monkey.c`), filed among
the debugging functions that are never reached (`docs/en/plan_capture.md`, I-DEBUG). `INO_fn_hConnectThisDevice` had two
inverted conditions, found by grafting in wave 10 (`docs/en/decompilation.md`).

### Emulated DirectInput 8

`port/dinput8.c` serves DirectInput 8 at the places of the game's method tables (`src/ino/ino.h`): first word = method
table, with the two-word header specific to CodeWarrior. Devices: one keyboard, one mouse, and one gamepad per host
gamepad, with axis range and dead zone; constant force rendered by the host's vibration. Data formats recognized by
their address: keyboard, mouse and gamepad (states of 256, 16 and 80 bytes) (file header; `docs/en/portage_natif.md`,
"Port layer").

### The host interface

`port/host/r3_host.h`: window, modes of the main screen, events, keyboard, mouse, gamepads, vibration. Its conventions:

* keys: DirectInput scan codes (DIK, 0 to 255), the ones the game expects; the backend translates its own;
* mouse: relative movement accumulated since the last read; left, right, middle buttons;
* gamepads: axes from −32,768 to 32,767, buttons 0 to 31, directional pad in hundredths of a degree (−1 at rest), like
  DirectInput;
* `R3HOST_PumpEvents` updates the state; the port then reads it, without callbacks.

Nothing other than the backend calls SDL: neither the Win32 emulation nor DirectInput (same header). The backend is
chosen at build time by `R3_HOST`: `port/host/sdl3/` on computers; `tools/native/build_vita.sh` takes
`port/host/vita/`.

### The PS Vita controls

`port/host/vita/r3_host_vita.c` and `docs/en/portage_natif.md` ("The game on Vita"): the screen, 960 × 544, is always "full
screen", and the controls are a DirectInput gamepad in the order of the game's default settings, read by displaying its
actions (`R3_DUMP_CONTROLS=1`):

| control | button or axis | action |
|---|---|---|
| △, ○ | 0, 1 | free look, grimace |
| ✕, □ | 2, 3 | jump, shoot |
| L, R | 4, 5 | roll, sidestep |
| SELECT, START | 8, 11 | help, menu |
| left stick | X, Y | movement |
| right stick | Z, Rz | camera |
| directional pad | hat | also the keyboard arrows; ✕ also counts as Enter, for the menus |

There is no command line and no terminal: the environment variables are read from `user/env.txt`, and the log goes to
`user/r3.log`, under `ux0:data/rayman3`. This log is written by a separate thread: written directly to the memory card,
it froze the game for up to one second per line (same section).

### Emulating the Windows window

`port/win32_window.c` (`docs/en/portage_natif.md`, "Port layer"): messages, `GetAsyncKeyState` and `GetKeyState`,
`MapVirtualKeyExA` and `ToAsciiEx` (DIK ↔ virtual key tables, character according to the host's keyboard layout), cursor,
title, rectangles. The GDI, used only for the restore image when focus returns and for the text of the loading screen,
has no effect.

The game makes sure it is the only instance with a named mutex, turns off the screen saver and hides the cursor during
play (`src/main/main_v16.c`, chapter 2). Closing the window becomes a `WM_CLOSE`; focus is reported at each
`PeekMessageA`.

**The display modes.** `CDisplayManager` and the mode enumeration of the fake Direct3D offer the real modes of the main
screen (distinct sizes, at least 640 × 480, desktop mode included); without a screen, a default list
(`docs/en/portage_natif.md`; `git log`, commit `5017bd3`).

### The port's full screen

`docs/en/portage_natif.md` ("Full screen and window", 2026-12-11):

* `FullScreen=1` in `\Preferences\Rayman3Port.ini` opens the game in full screen (0 by default, window);
* ⌘⌃F or ⌥↩︎ toggles during play, and the choice is saved; the shortcut key is **hidden from the game** until it is
  released, so that Enter does not confirm anything;
* it is a **desktop** full screen, with no change of screen mode: the game always renders at its own resolution, and the
  copy to the screen scales the picture, proportions kept, with black bars;
* the host layer keeps a **logical size**, the game's resolution: the window size returned to the game is always that
  one, and the mouse is converted to logical coordinates;
* a size larger than the screen (resolution in pixels of a Retina screen) gives a reduced window, proportions kept;
* the Vulkan swapchain is recreated as soon as the window's size in pixels changes.

On a screen wider than 4:3, the 3D widens and the interface stays in 4:3 in the center (setting `Stretch2D`,
chapter 8).

### The player's options

The game's options (`tdstGameOptions`, 36 bytes) follow the header in each save (`docs/en/format_sauvegarde.md`,
"Layer 2"). `GAM_g_ulDetailsValue` is an alias of the first field of `GAM_g_stOptions`, at the same address; in the
native port, the two were distinct globals, and copying the options over 36 bytes from the first one overwrote 32 bytes
at load time and corrupted the volumes at write time. They go through `GAM_g_stOptions` (`docs/en/portage_natif.md`,
"Saves never written, load menu empty"; `docs/en/decompilation.md`, 2026-12-07).

The menu's options page handles the value of the current line: axis inversion, vibration, stereo
(`src/ai_engine/menu2d.c`). The volumes go from 0 to 127 and are converted to dB by the game's table; their default
values are taken from the options (`docs/en/son_usnd.md`). The "nomu" question asked by `CMacGame` is replaced by a
"NoMusic" setting (same document, "Differences and uncertainties").

### The machine's settings

* **PC**: `Ubi.ini` (for example `TexturesQuality`); **Mac**: emulated registry `Preferences Data` (XML)
  (`docs/en/donnees_jeu.md`, "Other resources"). `Data/UbiSoft/Ubi.ini` is absent and optional in the Mac installation
  (`docs/en/decompilation.md`).
* **The port** reads and writes `.ini` files the Windows way (`port/win32_config.c`: sections, `clé=valeur` lines, names
  case-insensitive). An `.ini` outside the game's folder goes to the user's folder. The registry is read by the game
  only to find the browser when `ShellExecuteA` fails; no key exists here.
* **`Rayman3Port.ini`** (the user's `Preferences` folder, section `Rayman3`) carries the port's settings. It is created
  at the first launch with all the keys, their default value and a comment; the port never touches an existing file, but
  the game writes its own choices there (resolution, full screen).

The table in `port/win32_config.c`:

| keys | default (Vita) | role |
|---|---|---|
| `Width`, `Height` | 1024, 768 (960, 544) | resolution |
| `BitDepth` | 32 (16) | `tex32` or `tex16` textures |
| `VideoOption0` | 0 | display option stored by the game's menu, "role unknown" |
| `FullScreen` | 0 (1) | full screen |
| `MaxFPS`; `FrameRateLimit` | 60; 60 | the port's limit; the game's own limiter (0: none) |
| `ShowFPS` | 0 | frames per second in the window title |
| `Stretch2D` | 0 | 1: 2D stretched on a wide screen, as originally |
| `AdaptiveSync` | 0 | 1: original adaptive synchronization (chapter 2) |
| `LanguageCode` | 00 | text language (00 English, 01 French…) |
| `FilmsDir` | empty | folder of HD or converted movies, taken first; empty: `films` in the data (chapter 7) |
| `PCVideosDir`, `VideoSource` | empty | movies of the PC version; `mac` keeps the Mac's (chapter 7) |
| `XboxGrading`, `XboxGlow`, `XboxScreenFx`, `XboxLensDrops`, `XboxMirrorBlur` | 0 | Xbox effects (chapter 8); `XboxGlow` does nothing without the `.spc` files, `XboxGrading` loses the level's tint without them (`docs/en/packs.md`) |
| `XboxDataDir` | empty | extraction of the Xbox version, read in place |
| `TexturesAlpha32` | 0 (1) | in 16 bits, textures with a transparency gradient taken from `tex32` |
| `TexturePack` | 1 | replacement textures of a pack, if present |

**Which one wins**, from strongest to weakest (header of the same file): `--set Clé=Valeur` on the command line, for this
launch only; the user's file; `reglages_pack.ini`, at the root of the data, written by the pack tool; the default value.
If the game itself writes a key during play, its write wins over `--set`. A key already written, even to 0, is therefore
never replaced by a pack's. `--help` summarizes the folders, settings and useful variables, then exits without starting
the game (`port/glue/r3_glue.c`). The help, the comments of the settings file and the errors meant for the player follow
the system language (French or English; `R3_LANG` forces it); the logs are in English (`docs/en/portage_natif.md`,
"Language of the messages").

At the first launch, the `Preferences` folder did not exist and the resolution chosen in the menu was lost without an
error; `WritePrivateProfileStringA` now creates the folder (`git log`, commit `c3dbee3`).

### The paths

`port/r3_path.c` translates Windows-style paths: drive, mixed `\` and `/`, **virtual** current folder (never the host's),
case resolved component by component. The virtual executable is `C:\Rayman3\Rayman3.exe`; `\Rayman3\…` corresponds to the
data folder (`R3_DATA_DIR`); `\Rayman3\SaveGame`, `\Rayman3\Options` and any other absolute path correspond to the user's
folder (`R3_USER_DIR`, otherwise `~/Library/Application Support/Rayman3` or the XDG folder). The Mac port redirected
saves to `~/Library/Preferences/UbiSoft/Rayman 3/Saved`; the native port puts them under `<R3_USER_DIR>/SaveGame`
(`docs/en/portage_natif.md`). On Vita, everything is under `ux0:data/rayman3`: the data at the root, the settings, saves and
shaders in `user`.

### Scripted input

For tests without a player, `R3_INPUT_SCRIPT=fichier` reads lines `T down|up|press TOUCHE`, `T text CHAÎNE`,
`T focus out|in`, `T quit`, with T in seconds, in frames or relative (`docs/en/portage_natif.md`, "Scripted input"). In
rppc, keys sent by script to the original must carry their character for Enter and Esc, and are processed about 10 s late
during a capture; in window mode, after a long freeze, the game may stop reading its events ("dead keyboards", cause not
found) (`docs/en/decompilation.md`, "Bench on real game states").

### Focus

When focus is lost, the game pauses the sound (nested pauses, chapter 9); the port also pauses a movie, sound included
(chapter 7). `MAIN_fn_bIsAppliActiveAndReady` tests whether the application is active and ready (`src/main/main.c`).

## Where it lives

| | |
|---|---|
| the actions and keywords | `src/ipt/` (`ipt.h`, `ipt_read.c`, `ipt_keywords.c`, `ipt_keys.c`, `ipt_pad.c`) |
| the devices | `src/ino/` (`ino.c`, `ino_dev.c`, `ino_ffb.c`, `ino_monkey.c`) |
| emulated DirectInput | `port/dinput8.c` |
| the host | `port/host/r3_host.h`, `port/host/sdl3/r3_host_sdl3.c`, `port/host/vita/r3_host_vita.c` |
| the emulated Windows window | `port/win32_window.c`, `src/main/main.c`, `src/main/main_v16.c` |
| the options | `src/gam/gam_options.c`, `src/ai_engine/menu2d.c`, `src/sav2/` |
| the settings and paths | `port/win32_config.c`, `port/r3_path.c`, `port/win32_files.c`, `port/glue/r3_glue.c` (`--help`, `--set`) |
| the findings | `docs/en/portage_natif.md` ("Port layer", "Full screen and window", "The game on Vita"), `docs/en/format_sauvegarde.md`, `docs/en/bugs_originaux.md` |

## What is not established

* **The gamepad, the mouse in game and force feedback** were never captured in the original (`docs/en/plan_capture.md`,
  steps M09 and M10, "assumed"); `docs/en/plan_capture.md` ("End of the captures") defers their verification to the playable
  port. On Vita, everything goes through the console's controls, presented as a gamepad; **on macOS, the gamepad has not
  been tried yet** (`docs/en/portage_natif.md`, "Games played"). There the SDL3 host gives the raw axes of the device:
  depending on the model, the axis read for the camera may be a trigger (same document, "Right stick").
* **Two overflows reported by AddressSanitizer** in `INO_fn_wLinkMouseWithGLD` and `INO_fn_lMouseAxis` are listed as open
  problems in wave 20 (`docs/en/portage_natif.md`); the sources read do not say whether they are resolved.
* **The "dead keyboards"** of rppc in window mode: cause not found; the explanation by the character of the keys is "to
  be verified" (`docs/en/decompilation.md`).
* **The keyword types that are never used** are "assumed" to be unused.
* **The behavior of `CDisplayManager`** in the Mac port is not decompiled; the glue offers a version of its own.
* **The debugging keys** (engine screenshot, map selection, debugging cameras) were never reached
  (`docs/en/plan_capture.md`, I-DEBUG, "assumed").
