# rayman3-source-port

*[Version française](README.fr.md)*

A **source port** of *Rayman 3: Hoodlum Havoc* (Ubisoft, 2003), built on a **functional decompilation** of the game
engine: readable C, checked function by function against the original Mac executable, then ported to modern systems. It runs on macOS (Apple Silicon) and PS Vita; Intel Mac and Windows builds are experimental.

> **This is not a static recompilation.** No machine code is translated automatically and nothing is emulated: the game
> is rewritten in C with named functions, typed structures and comments, and compiled like any other program. It is not a
> *matching* decompilation either: the goal is identical behavior, not an identical binary.

> **AI disclosure.** This project was made with extensive use of generative AI. The decompiled C, the port, the tools, the
> documentation and the English translation of the comments were largely written by Claude (Anthropic), under the
> direction of the project's author; every commit up to the first public version is co-authored by it. This is why so much
> weight is put on automatic comparison with the original program. What those tests do not cover (the port itself,
> function roles marked "assumed", explanations in the documentation) may contain mistakes: check before relying on it.

**No game data is included.** You need your own copy of the game (PC or Mac version).

## Status

| | |
|---|---|
| Game code | about 3,700 of the 6,800 functions of the original main binary are written in C; the rest is mostly libraries, dead code and platform layers replaced by the port |
| Checked against the original | about 2,950 functions give bit-identical results on the test bench |
| macOS (arm64) | playable: 3D, sound, music, movies, saves, 60 fps |
| macOS (Intel) | experimental: behaves like the arm64 build in two levels under Rosetta; movies skipped by default, not tried on a real Intel Mac |
| PS Vita | playable: native GXM renderer, hardware-decoded movies |
| Windows (x64) | experimental: cross-compiled, runs under Wine (CrossOver); movies skipped, not tried on a real PC |
| Not tested yet | bosses, bonus levels, photo album, and the worlds after the first few have not been played through |

The sources describe what is proven and what is only assumed: see [`docs/en/`](docs/en/README.md).

## Quick start (macOS)

You need an Apple Silicon Mac, [Homebrew](https://brew.sh), and the data of your copy of the game.

```sh
./build.sh deps --install      # llvm, SDL3, Vulkan (MoltenVK), FFmpeg, libpng, jpeg-turbo, shaderc
./build.sh                     # about ten seconds -> build/macos/r3
./run.sh "/path/to/Rayman 3"   # folder that contains GAMEDATABIN
```

**Which folder?**

- PC version: the installation folder, the one that contains `Gamedatabin` and `videos`;
- Mac version: the `Data` folder of the installation, the one that contains `GAMEDATABIN` and `Videos`.

Files are only read, never modified or converted. Byte order (PC or Mac) is detected automatically.

## Intel Mac (experimental)

Builds from an Apple Silicon or Intel Mac, with `brew install cmake ninja` in addition to the dependencies above. The
script downloads SDL3 and MoltenVK and builds libpng and libjpeg-turbo the first time.

```sh
./build.sh macos-intel         # -> build/macos-intel/r3, libSDL3.dylib and libMoltenVK.dylib
R3_EXE=build/macos-intel/r3 ./run.sh "/path/to/Rayman 3"
```

The three files can be copied together to another Mac: it needs macOS 12 or later and nothing from Homebrew. The program
is not notarized: macOS may block it if it was downloaded. Movies are skipped unless you build with an x86_64 FFmpeg
(header of `tools/native/build_macos_intel.sh`).

## PS Vita

You need [vitasdk](https://vitasdk.org) with zlib, libpng and libjpeg-turbo (`vdpm`), CMake and Ninja. SDL3 is downloaded
and built by the script.

```sh
./build.sh vita                # -> build/vita/rayman3.vpk
```

1. Install `rayman3.vpk` on the console.
2. Copy the game data to `ux0:data/rayman3` (so that `ux0:data/rayman3/GAMEDATABIN` exists).
3. The shader compiler `libshacccg.suprx`, extracted from your console, must be in `ur0:data/`.
4. Movies must be converted: `tools/video/convert_films.sh`. The `vita` profile of `tools/pack/r3pack.py` prepares a
   complete data folder ([`docs/en/pack_vita.md`](docs/en/pack_vita.md)).

## Windows (experimental)

Cross-compiled from macOS with `brew install mingw-w64 cmake ninja` in addition to the macOS dependencies. The script
downloads SDL3 and builds zlib, libpng and libjpeg-turbo the first time.

```sh
./build.sh windows             # -> build/windows/r3.exe and SDL3.dll
```

Copy both files into the folder of a PC installation (or set `R3_DATA_DIR`), and run `r3.exe`. It needs Windows 10 1903
or later, a Vulkan driver, and a processor with FMA (2013 or later). Settings and saves are in `%APPDATA%\Rayman3`.
Movies are skipped unless you build with a Windows FFmpeg (header of `tools/native/build_windows.sh`).

## Settings

`./run.sh --help` lists every option. Help and player messages are in English, or in French on a French
system (`R3_LANG=en` or `R3_LANG=fr` forces the choice); logs are in English. Settings are in `Rayman3Port.ini`, created on
first launch in `~/Library/Application Support/Rayman3/Preferences/`; saves are in the same `Rayman3` folder. For a single run:

```sh
./run.sh "/path/to/Rayman 3" --set FullScreen=1 --set Width=1920 --set Height=1080
```

| Setting | Effect |
|---|---|
| `Width`, `Height`, `FullScreen` | resolution and full screen (also Option+Enter in game) |
| `MaxFPS` | frame rate limit (60) |
| `Stretch2D` | 0: menus and HUD kept in 4:3 on a wide screen; 1: stretched as in the original |
| `LanguageCode` | text language (00 English, 01 French…); voices: environment variable `R3_SOUND_LANG` |
| `XboxGrading`, `XboxGlow`, `XboxScreenFx`, `XboxLensDrops`, `XboxMirrorBlur` | optional effects from the 2003 Xbox version, off by default (see below) |
| `TexturePack` | HD replacement textures from a data pack (see below) |

Default keys: arrows to move, C to jump (hold in the air to glide), Space to punch, Ctrl to aim, X to look around, W to
roll, Escape for the menu. They can be changed in the game's options.

## Xbox effects and HD textures

Both are optional and need files that are not in this repository: use your own copies.

**Xbox effects.** The 2003 Xbox version had richer colors and effects missing on PC and Mac. The port reproduces them:

| Setting | Effect | Xbox files needed |
|---|---|---|
| `XboxGrading` | more saturated and contrasted lighting | partly: without them, no tint specific to each level |
| `XboxGlow` | halo around bright objects (lums, flames) | **yes**: no effect without them |
| `XboxScreenFx` | outlines and desaturation when cages are freed | no |
| `XboxMirrorBlur` | slightly blurred reflections | no |
| `XboxLensDrops` | drops on the lens in the rain (cut from the released Xbox version) | no |

The files needed are the small `.spc` settings files, one per level. Set `XboxDataDir` to the folder of an extracted Xbox
version (the one that contains `gamedatabin`); it is only read:

```sh
./run.sh "/path/to/Rayman 3" --set XboxGrading=1 --set XboxGlow=1 --set XboxScreenFx=1 --set XboxMirrorBlur=1 \
    --set XboxLensDrops=1 --set XboxDataDir="/path/to/xbox/extracted"
```

![Without and with the Xbox effects, in Intro_10, Intro_15 and Wood_10](docs/images/effets_xbox.jpg)

**HD textures.** The port can replace textures with larger ones, for instance those of the *Better Rayman 3 HD* fan pack or
of *Rayman 3 HD*. They must first be converted into a data pack (Python 3 with Pillow). The Mac version's `Data`
folder is the base of the pack. Describe your copies in a `sources.json` file; all entries except `mac` are optional:

```json
{"mac": "/path/to/Rayman 3/Data",
 "br3hd": "/path/to/Better Rayman 3 HD/files/added_files",
 "hd_textures": "/path/to/USRDIR/Gamedata/World/Graphics/TexturesDDS",
 "xbox": "/path/to/xbox/extracted"}
```

```sh
python3 tools/pack/r3pack.py --sources=sources.json --profil=remaster --sortie=/path/to/pack --liens
./run.sh /path/to/pack
```

For each texture, the tool takes the first source that is larger than the original and shows the same drawing (*Better
Rayman 3 HD*, then *Rayman 3 HD*, then Xbox). With all sources: about 2,200 textures, 2.1 GB, 15 minutes. `--liens` links
unchanged files instead of copying them. The pack also enables the Xbox effects, unless your `Rayman3Port.ini` already
sets them (it does once created: change them there or with `--set`). `--set TexturePack=0` shows the original textures
again. Details: [`docs/en/packs.md`](docs/en/packs.md).

![Original and HD textures, close-ups of the same levels](docs/images/textures_hd.jpg)

## How it works

The Mac version (PowerPC, 2003) was chosen as the reference because its executable keeps thousands of function names with
their parameter types, and describes its data structures field by field.

1. Each function is read in the original and rewritten in C under `src/`.
2. The test bench runs the original function and the rewritten one in an emulated PowerPC processor, on random inputs and
   on memory snapshots taken in game, and compares results bit by bit.
3. The same C, compiled for a modern system, is connected to `port/`, which replaces Windows, DirectX and the sound
   library of the time.

| Folder | Content |
|---|---|
| `src/` | the game: one folder per engine module (AI, camera, collisions, rendering…) |
| `port/` | the port: window and input, renderers (Vulkan, GXM), sound, movies, level loader |
| `include/` | structures read from the original executable (generated) |
| `tools/` | build scripts, test bench, data analysis, data packs |
| [`docs/en/`](docs/en/README.md) | findings: file formats, bugs of the original, comparison of versions, port journal |
| [`manual/en/`](manual/en/README.md) | reference manual |
| [`book/en/`](book/en/README.md) | book to read in order |
| [`tutorial/en/`](tutorial/en/README.md) | hands-on course |

The documentation is translated from French: the original of each page is one folder up (`docs/`, `manual/`…), with the same
file name, and code comments refer to those paths. **Code comments are in both languages**: French first, then English after `EN:`.

## Contributing

Building and running the game needs nothing but this repository. The test bench also needs the original Mac executable
and a specific environment that cannot be distributed: see [`docs/en/decompilation.md`](docs/en/decompilation.md).

- `src/` stays faithful to the original, bugs included ([list](docs/en/bugs_originaux.md)); native-only changes go under
  `#ifdef R3_NATIVE` or in `port/`.
- The comment before each function starts with its address in the original (`/* 0x7fa00 : …`): tools rely on it.
- Write comments in French and English, with the English part after `EN:`.
- Player-facing messages go through `R3_TR("français", "English")` (`port/r3_lang.h`); logs and traces are in English only.
- Never commit game data, original code or disassembly.

## Legal

This is an unofficial fan project, not affiliated with or endorsed by Ubisoft. *Rayman* and *Rayman 3: Hoodlum Havoc* are
trademarks of Ubisoft Entertainment. The game, its data and the original code belong to their respective owners; the code
in `src/` is derived from them.

**No license has been chosen for this repository yet**: until then, all rights are reserved on the port, the tools and the
documentation. `port/third_party/stb_vorbis.c` is by Sean Barrett (public domain or MIT).
