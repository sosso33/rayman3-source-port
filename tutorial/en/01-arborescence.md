# Lesson 1 — The source tree

*[Version française](../01-arborescence.md)*

## Goal

Know what each of the four folders of the repository contains (`src/`, `port/`, `tools/`, `docs/`), where a name that
the game calls comes from, and read the report of a link that fails.

## Read

* `docs/en/decompilation.md`, section "Recompiled code (src/) and differential bench", up to but not including "Benches": the
  address comment rule, the compilation rules, readability.
* `docs/en/portage_natif.md`, section "Port layer" (`grep -n '^## Couche' docs/en/portage_natif.md`, then `sed -n` over
  about a hundred lines): what `port/` contains, layer by layer.
* `tools/native/inventory.py`: the docstring only, fifteen lines.

## Run

### The four folders

```
ls src | wc -l
ls src/*/*.c | wc -l
cat src/*/*.c | wc -l
```

```
      68
     279
  148773
```

| folder | what it contains | compiled for |
|---|---|---|
| `src/` | the decompiled **game code**: one folder per engine module (`mth` mathematics, `hie` hierarchy, `col` collision, `cam` camera, `gli` display, `snd` sound on the game side, `ai*` the AI…), plus `src/platform/` (base types, rules) | 32-bit PowerPC (the bench) **and** arm64 (the native game) |
| `port/` | the **port**: what the libraries around the engine provided on Mac (imitated Win32, DirectInput, Direct3D 8, the usnd sound layer, QuickTime), rewritten behind interfaces | arm64 only |
| `tools/` | the Python and shell tools: benches, data readers, reference loader, native build | — |
| `docs/` | the studies and listings, dated; `docs/en/bugs_originaux.md` lists the bugs of the original that the code reproduces | — |

`src/` is **a single source for two targets**. Everything that makes sense only in native (64 bits, native loader,
traces) is under `#ifdef R3_NATIVE`: the bench compiles without it, the native game with it. Lesson 5 shows how to prove
that a native change does not touch the bench's version.

The file names in `_v7`, `_v11`, `_v16`, `_v22`… (74 files) say in which **wave** of work the code was written
(`docs/en/decompilation.md`, section "Status"): `src/main/main_v16.c` contains `WinMain`, written at wave 16. It is not a
version of the file: `main.c` and `main_v16.c` live together, with different functions.

### `port/`, layer by layer

```
ls port port/*/
```

Each layer has **one interface** and **one or more backends**:

| layer | interface | backends | chosen by |
|---|---|---|---|
| system (threads, locks, time) | `port/sys/r3_sys.h` | `posix/` | `R3_SYS` |
| host (window, input) | `port/host/r3_host.h` | `sdl3/` | `R3_HOST` |
| rendering | `port/render/r3_render.h` | `vulkan/`, `null/` | `R3_RENDER` |
| sound | `port/sound/r3_sound.h` | `sdl3/`, `null/` | `R3_SOUND` |
| video | `port/video/r3_video.h` | `ffmpeg/`, `null/` | `R3_VIDEO` |

Above the interfaces, without a backend:

* `port/*.c`: the Win32 and Mac services that the game calls by name (`win32_sync.c` threads and semaphores,
  `win32_files.c` files, `r3_path.c` translation of Windows paths, `cpp_classes.c` the C++ classes of the Mac port
  rewritten in C…);
* `port/glue/`: the **game-side glue**, compiled with the headers of `src/`: `r3_glue.c` (the `main`), `d3d8.c`
  (Direct3D 8 emulated on the rendering interface), `snd.c` (the 53 usnd functions the game calls), `r3_zones.c` (the
  loader plugged into the game), and the debugging traces;
* `port/loader/`: the native level loader.

The rule that holds all this together: **nothing outside a backend calls a platform API**. No SDL outside `*/sdl3/`, no
Vulkan outside `render/vulkan/`, no pthreads outside `sys/posix/`. Lesson 9 checks it.

### Where a name comes from

Open `src/platform/r3_base.h` and `src/platform/r3_port.h`. The game code includes **no system header**: it declares
itself what it calls. Example, `R3_MemMove`: the original called `BlockMoveData(source, destination, taille)` from the
Mac toolbox; the C writes `R3_MemMove(destination, source, taille)`, and the port defines it (`port/r3_services.c`). How
many files of `src/` depend on it:

```
grep -rl "R3_MemMove(" src | wc -l
```

```
      71
```

## Change

Break this link on purpose: in `port/r3_services.c`, rename the definition of `R3_MemMove` to `R3_MemMove_essai` (a
single line, the one that starts with `void R3_MemMove(`), then rebuild:

```
sed -i '' 's/^void R3_MemMove(void \*p_vDst/void R3_MemMove_essai(void *p_vDst/' port/r3_services.c
git diff --stat
tools/native/build.sh $T/build
```

```
 port/r3_services.c | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
compiled 319 files, 0 failure(s)
link failed: /tmp/r3tuto/build/link.log
  "_R3_MemMove", referenced from:
1 symboles non définis : {'portage': 1}

fonction (0) : 

système (0) : 

portage (1) : R3_MemMove

autre (0) : 

fonctions du jeu non écrites, par famille :
```

## Verify

Three things to read in this report:

* `0 failure(s)`: each file compiles on its own. The defect appears only at link time;
* `portage (1) : R3_MemMove`: `tools/native/inventory.py` has **classified** the missing symbol. The categories say what
  to do: `globale` (a variable of the original to define), `fonction` (a game function not yet written in C), `système`
  (an import from the Mac libraries that the port must provide), `portage` (an `R3_…` service of `r3_port.h`), `autre`
  (other, to be examined);
* there is no longer an executable:

```
ls $T/build/r3
```

```
ls: /tmp/r3tuto/build/r3: No such file or directory
```

The linker detail is in `$T/build/link.log`: `"_R3_MemMove", referenced from:` followed by the object files that call it.
When a change brings up a longer list, start with the category, not with the first name.

With `R3_REGEN=1`, a `globale` line in this report would have triggered the regeneration of the globals **in the shared
tree**, then a second build.

## Undo

```
git checkout -- port/r3_services.c
git status --short
tools/native/build.sh $T/build
```

```
compiled 319 files, 0 failure(s)
linked: /tmp/r3tuto/build/r3 (arm64; render vulkan, sound sdl3, video ffmpeg)
```

`git checkout -- fichier` is suitable only if the file contains nothing else of yours; otherwise, restore the line by
hand. In both cases, rebuild: the executable does not follow by itself.
