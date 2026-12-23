# Lesson 9 — Adding a backend in `port/`

*[Version française](../09-un-dorsal.md)*

## Goal

Write a complete (small) rendering backend, select it at build time, run it under the game, and check the rule that
organizes all of `port/`: **nothing outside a backend calls a platform API**.

## Read

* `docs/en/portage_natif.md`, "Port layer", the paragraph **System layer**: why the rule exists (a
  platform such as the PS Vita creates threads only through its own API; if a single file outside the backend calls
  pthreads, the whole port depends on it).
* `port/render/r3_render.h` in full: this is the contract. Each function has a comment line.
* `port/render/null/r3_render_null.c` in full: 66 lines, the smallest possible backend.
* `tools/native/build.sh`, the lines that choose the backends (`R3_SYS`, `R3_HOST`, `R3_RENDER`, `R3_SOUND`, `R3_VIDEO`)
  and the loop that compiles `port/render/$R3_RENDER/*.c`.

## What a backend is here

An **interface** is a C header of `port/<couche>/`: functions `R3REN_…` (rendering), `R3SND_…` (sound), `R3HOST_…`
(host), `R3SYS_…` (system), `R3VID_…` (video, served to the game by `R3MOV_Play`). A **backend** is a folder
`port/<couche>/<nom>/` that defines them all. `build.sh` compiles **one** backend per layer, chosen by a variable; there
is neither a table of pointers nor dynamic loading: the choice is made at link time.

A rendering backend may have its own `build.sh` (read by `tools/native/build.sh`) to add options, libraries and steps:
`port/render/vulkan/build.sh` compiles the shaders and adds `-lvulkan`. The `null` backend does not need one.

The `null` backend draws nothing but **counts**: frames, draws, primitives, clears, texture uploads, written at closing
time if `R3_RENDER_STATS` is set. It serves to run the game where there is no GPU, and to separate a defect of the engine
from a rendering defect.

## Run

The rule, checked by three searches (no output expected):

```
grep -rlE '\bSDL_[A-Za-z]+\(' port src | grep -v '/sdl3/'
grep -rlE '\bvk[A-Z][A-Za-z]+\(' port src | grep -v '/vulkan/'
grep -rlE '\bpthread_[a-z_]+\(' port src | grep -v '/posix/'
```

Nothing: no file outside the SDL3 backends calls SDL, none outside `render/vulkan/` calls Vulkan, none outside
`sys/posix/` calls pthreads. The game code (`src/`) and the glue (`port/glue/`) see only the interfaces.

## Change

Create a `journal` (log) backend: a copy of `null` that writes, every 300 frames, how many draws the game submitted.

```
mkdir port/render/journal
cp port/render/null/r3_render_null.c port/render/journal/r3_render_journal.c
```

In the copy, change the first line (the comment), the label `[render null]` to `[render journal]`, and replace
`R3REN_Present` with:

```c
void R3REN_Present(void)
{
    static uint64_t ullDrawsBefore;
    r3r_stStats.ullFrames++;
    if (r3r_stStats.ullFrames % 300 == 0) {
        printf("[journal] image %llu : %llu dessins sur les 300 dernières images\n",
               (unsigned long long)r3r_stStats.ullFrames, (unsigned long long)(r3r_stStats.ullDraws - ullDrawsBefore));
        ullDrawsBefore = r3r_stStats.ullDraws;
    }
}
```

Build with this backend, and close the game cleanly with a script to get the closing report:

```
R3_RENDER=journal tools/native/build.sh $T/build
ls $T/build/obj | grep -i render
printf '30 quit\n' > $T/quit.txt
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 45 $T/l09.log \
    R3_NO_VIDEO=1 R3_RENDER_STATS=1 R3_INPUT_SCRIPT=$T/quit.txt
cat $T/l09.log
```

## Verify

```
compiled 319 files, 0 failure(s)
linked: /tmp/r3tuto/build/r3 (arm64; render journal, sound sdl3, video ffmpeg)
port_render_common_r3_fx.c.o
port_render_common_r3_png.c.o
port_render_common_r3_render_mt.c.o
port_render_journal_r3_render_journal.c.o
```

A single rendering backend, yours, with the three files common to all (`port/render/common/`): `build.sh` compiled neither
`vulkan` nor `null`. The game's log:

```
done
2026-12-12 01:10:08.643 r3[50823:3967578] [script] /tmp/r3tuto/quit.txt: 1 events
[loader] big-endian (Mac) data (byte order detected on fix)
[pack] replacement textures: none
level checksum doesn't match with fix checksum !!!
[journal] image 300 : 124679 dessins sur les 300 dernières images
[journal] image 600 : 144256 dessins sur les 300 dernières images
[journal] image 900 : 122992 dessins sur les 300 dernières images
[journal] image 1200 : 113143 dessins sur les 300 dernières images
[journal] image 1500 : 96144 dessins sur les 300 dernières images
2026-12-12 01:10:38.659 r3[50823:3967578] [script] 30.02 s, frame 1750: quit 0x00
[render journal] 1747 frames, 687879 draws, 57056198 primitives, 3468 clears, 2578 texture uploads
```

* no more `[vulkan]` line: no graphics device was opened;
* three to five hundred draws per frame on the title screen, which vary with what the camera sees;
* the `[render journal]` report appears only thanks to the `quit`: `run.sh` kills the game otherwise, and
  `R3REN_Shutdown` is never called.

The whole game runs without a GPU: loading, AI, sound, menus. This is what makes it possible to look for a logic defect on
a machine without Vulkan, or to measure the engine without the cost of rendering.

Now, break the rule on purpose. Add an SDL call at the end of your folder (a **rendering** backend has no business talking
to SDL: the window is the host's concern):

```
echo '/* essai */ static void r3r_vEssai(void) { SDL_Log("x"); }' >> port/render/journal/r3_render_journal.c
grep -rlE '\bSDL_[A-Za-z]+\(' port src | grep -v '/sdl3/'
```

```
port/render/journal/r3_render_journal.c
```

The search finds it. Remove the line (`sed -i '' '$d' port/render/journal/r3_render_journal.c`) and run the search again:
nothing any more. If a rendering backend needs something from the window, it asks the host interface for it, as Vulkan does
(`R3HOST_Vulkan…`, `R3HOST_WindowPixelSize` in `port/host/r3_host.h`): it is the SDL3 host that creates the surface.

## Undo

A new folder does not appear in `git diff`: you must delete it, and check `git status`.

```
rm -r port/render/journal
git status --short
tools/native/build.sh $T/build
```

Without `R3_RENDER`, `build.sh` goes back to the `vulkan` backend. Check it at the next launch: the `[vulkan]` line must
be back at the top of the log.
