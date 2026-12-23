# Lesson 0 — Installation and first launch

*[Version française](../00-installation.md)*

## Goal

Check that the environment is complete, compile the native game into your own folder, and run it for 40 seconds
without a window or sound, knowing how to read the few lines it writes.

## Read

* `README.fr.md` of the repository, then `docs/en/decompilation.md`, sections "Environment" and "Tools" only. The rest
  will serve you in lessons 2 and 3.
* `tools/native/build.sh`: the first twenty lines (what the script compiles, and with which options) and the last ones
  (the linking and the aliases).
* `tools/native/run.sh` in full: fifteen lines.

Nothing else for now. `docs/en/portage_natif.md` is more than 100 KB: you never go through it in full, you look for a
section with `grep -n '^## ' docs/en/portage_natif.md` and then read the slice with `sed -n`.

## Run

### 1. What you need

All the commands of the course start from the root of the repository:

```
cd rayman3-source-port
T=/tmp/r3tuto
export R3ENV=/Volumes/r3env   # mount point, read by the tools (this is their default value)
mkdir -p $T
```

Three inputs are not in the repository:

| input | what it is | used for |
|---|---|---|
| `$R3ENV` | APFS image: Mac OS X 10.4 PowerPC root, installed game, PC data | the data of the native game (lessons 0 to 11), the sounds (lesson 7) |
| `../mac/fragments/00_Rayman_3.pef` | the code fragment of the Mac 1.0.2 executable | the bench (lessons 3 and 5), reading the original (lesson 2) |
| `build/functions.tsv`, `build/unicorn-g4/` | the function index and the bench's corrected Unicorn | the same |

The image is mounted **read-only**:

```
hdiutil attach r3env.sparsebundle -readonly -nobrowse -mountpoint $R3ENV
mount | grep r3env
```

```
/dev/disk5s1 on /Volumes/r3env (apfs, local, nodev, nosuid, read-only, journaled, noowners, nobrowse, ...)
```

The word to look for is `read-only`. The native game opens its levels for reading and writing without ever writing to
them; the port falls back to read-only when writing is refused. Mounting the image read-only makes any write error
impossible rather than rare.

On the host side, Homebrew must provide: `llvm` (the clang that compiles everything, including for PowerPC), `sdl3`,
`libpng`, `jpeg-turbo`, `vulkan-headers`, `vulkan-loader`, `molten-vk`, `shaderc` (for `glslc`) and `ffmpeg`.
On the Python side: `unicorn` and `capstone` in the user's packages (run `python3` without `-I`, otherwise they are not
found).

```
ls -d /opt/homebrew/opt/{llvm,sdl3,jpeg-turbo,libpng,vulkan-headers,vulkan-loader,molten-vk,shaderc,ffmpeg}
python3 -c "import unicorn, capstone; print(unicorn.__version__, capstone.__version__)"
```

```
2.1.4 5.0.7
```

### 2. Compile

```
tools/native/build.sh $T/build
```

```
compiled 319 files, 0 failure(s)
linked: /tmp/r3tuto/build/r3 (arm64; render vulkan, sound sdl3, video ffmpeg)
```

Allow about ten seconds (parallel compilation). What the script does, in order:

1. it deletes the previous executable and objects from `$T/build`;
2. it compiles all of `src/` (the game code, 279 files) for arm64 with `-DR3_NATIVE`, then `port/glue/` (the glue,
   compiled like the game), then the layers of the port (`port/`, with warnings);
3. it chooses one **backend** per layer: system `posix`, host `sdl3`, rendering `vulkan`, sound `sdl3`, video `ffmpeg`
   if its headers are there;
4. it links `$T/build/r3`, with the **aliases** of `tools/native/aliases.txt` (functions with the same code).

Two variables to know:

* `R3_SOUND=null`: silence; the `null` backend keeps the state of the voices without mixing anything. By default, the
  real sound (`sdl3`);
* `R3_REGEN=1`: **to be avoided during the course**. It regenerates the aliases and, if a global is missing, runs
  `tools/native/gen_globals.py --apply`, which rewrites the blocks of globals of dozens of files of `src/` (lesson 10).

The first line of output is the one to look at: `0 failure(s)`. If there are any, the detail is in
`$T/build/compile.log`, and the script stops before linking.

### 3. Run, 40 seconds

```
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/run.log
cat $T/run.log
```

```
stopped after 40 s
[settings] /tmp/r3tuto/user/Preferences/Rayman3Port.ini created with the default values
[vulkan] Apple M3 (API 1.1.357), offscreen
[loader] big-endian (Mac) data (byte order detected on fix)
[pack] replacement textures: none
level checksum doesn't match with fix checksum !!!
```

`run.sh` sets everything an unattended launch requires:

* `SDL_VIDEO_DRIVER=dummy`: no window. Vulkan then renders **offscreen** ("offscreen" in the `[vulkan]` line): the frames
  exist, they can be captured (lesson 8), nobody sees them;
* `SDL_AUDIO_DRIVER=dummy`: no sound on the speakers, even with the SDL3 backend;
* `R3_DATA_DIR`: the Mac data of `$R3ENV`;
* `R3_USER_DIR`: where the game puts saves and options. Always give your own: by default it would be
  `$R3_NATIVE_OUT/user`, which the next compilation would delete;
* the log is cut at 20 MB, and the process is **always killed** at the end of the time limit (`kill -9`): "stopped after
  40 s". If the game stops by itself, the line becomes "done".

`[settings]`: on the first launch, the port creates its settings file in `$T/user`. `[pack]`: no texture pack in the
data. The three other lines of the game:

* `[vulkan] … offscreen`: the rendering backend found a Vulkan device (here through MoltenVK);
* `[loader] big-endian (Mac) data`: the **native loader** (`port/loader/`) recognized the byte order of the file
  `fix.lvl`. The Mac levels are 32-bit big-endian memory images; the loader translates them into arm64 structures as it
  reads them;
* `level checksum doesn't match with fix checksum !!!`: **this is not an error of the port.** It is the original game
  that writes it, and it writes it on Mac too: the levels remade for the Mac never updated the checksum of the fix. The
  game continues. This is recorded in `docs/en/bugs_originaux.md`, section "Game data".

In 40 seconds, the game played the introduction movies, loaded the first level (`menumap`) and displayed the title
screen; you did not see it, and that is intended: lesson 8 shows you how to capture it.

## Change

Nothing in the code for this lesson. The change concerns the launch: add two listings, `R3_RENDER_STATS=1` (the Vulkan
backend counts its frames) and `R3_D3D_STATS=1` (the Direct3D glue counts the game's calls):

```
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 45 $T/run2.log \
    R3_RENDER_STATS=1 R3_D3D_STATS=1
grep -m1 '^\[vulkan\] frame' $T/run2.log
```

The variables passed **after** the name of the log go to the game only (`env "$@"` in `run.sh`): this is the way to give
them without leaving them lying around in your shell.

## Verify

The first listing of the backend looks like this:

```
[vulkan] frame 600: 780.6 fps, backend 0.03 ms/frame (draws 0.00, present 0.03), GPU 0.13 ms/frame, 1.0 passes/frame (1.0 cleared on load), 598 draws, 1 pipelines (9 ms, at most 9.3), 20 texture uploads
```

One draw per frame, a single pipeline, hundreds of frames per second: this is not the game, it is the **movie** going
through the rendering layer (one texture uploaded, one quad drawn). The game itself draws thousands of primitives per
frame and is capped at 60 frames per second. Further down in the same log:

```
[d3d] ==== dump at frame 60 ====
```

Two different frame counters: `[vulkan] frame N` counts **everything** the backend presents, movies included;
`[d3d] frame N` counts only the frames of the **game** (the Direct3D `Present` calls). The captures of lesson 8 follow
the second. Keep this distinction in mind: it is the first pitfall of the course.

From lesson 4 on, we will often add `R3_NO_VIDEO=1`: the movies are treated as played, as if each had been skipped with
a key, and the title screen arrives earlier.

## Undo

Nothing to undo in the repository:

```
git status --short
```

must show nothing other than what was there before you. The folder `$T/user` contains only
`Preferences/Rayman3Port.ini`, created on the first launch: after that, the game writes there only when saving or when
storing its options, which nobody asked for.
