# Lesson 10 — The pitfalls

*[Version française](../10-les-pieges.md)*

## Goal

Recognize by their **symptom** the errors that have already cost time in this repository (and during the writing of this
course). What they have in common: each command succeeds, and does not do what you think. The defense is always the same:
**check the effect, not the exit code** (an expected line in the log, an image written, a count).

## Read

* `docs/en/portage_natif.md`, the entry "**Tool**: `build.sh` runs `gen_globals.py --apply` on the shared tree…"
  (`grep -n 'arbre partagé' docs/en/portage_natif.md`).
* `tools/native/build.sh`, the last five lines.
* `docs/en/bugs_originaux.md`, the section "Game data", first item.

## Run: six pitfalls reproduced

### Pitfall 1 — the executable that kept the change

It happened while writing this course. After lesson 5, the source was restored:

```
git checkout -- src/ai/ai.c
git status --short
```

(no tracked file modified), then, without rebuilding, the launch of lesson 7:

```
grep -c '^\[proc\]' $T/l07.log
grep -m2 '^\[proc\]' $T/l07.log
```

```
80
[proc] 188
[proc] 653
```

Eighty lines of a trace that no longer exists in any file. `git diff` is empty, and the executable of `$T/build` still
executes the code of lesson 5. If the change had been a change of behavior rather than a trace, every measurement taken
afterwards would have been about code that cannot be found.

`build.sh` does not use `make`: it deletes its objects and recompiles everything, so there is no timestamp pitfall. The
pitfall is **not running it**. The defense: after each rollback, rebuild, and check on a launch that the effect is gone:

```
tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 20 $T/propre.log R3_NO_VIDEO=1
grep -c '^\[proc\]' $T/propre.log
```

```
0
```

### Pitfall 2 — regenerating the globals in the shared tree

`R3_REGEN=1 tools/native/build.sh` is for the maintainers: if the link finds a missing global, the script **rewrites the
blocks of generated globals in `src/`** (`tools/native/gen_globals.py --apply`: the repository, not your folder). This
course never sets it. **The symptom**, if it happens to you: `git status` shows dozens of modified files of `src/` that
you did not open. Do not "restore" them in bulk if others are working in the same tree: ask first.

### Pitfall 3 — variables that are only one

The shell of this Mac is zsh, which does not split a variable into words:

```
V="R3_A=1 R3_B=2"
env $V sh -c 'echo "A=[$R3_A] B=[$R3_B]"'
env ${=V} sh -c 'echo "A=[$R3_A] B=[$R3_B]"'
```

```
A=[1 R3_B=2] B=[]
A=[1] B=[2]
```

Passed to `run.sh` in the form `$V`, your set of variables becomes **a single** variable with strange contents, and the
others are not set. The game does not complain: a missing `R3_*` variable is a trace that does not switch on. Write
`${=V}`, or the variables themselves, and check the expected log line.

### Pitfall 4 — the capture that wrote nothing

```
rm -rf $T/cap2      # the capture folder does not exist
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/sanscap.log \
    R3_NO_VIDEO=1 R3_RENDER_CAPTURE=600 R3_RENDER_CAPTURE_DIR=$T/cap2
cat $T/sanscap.log
```

```
stopped after 40 s
[vulkan] Apple M3 (API 1.1.357), offscreen
[loader] big-endian (Mac) data (byte order detected on fix)
[pack] replacement textures: none
level checksum doesn't match with fix checksum !!!
```

No `[d3d] frame 600 captured` line, no error message: the folder did not exist, writing the PNG failed silently
(`r3d_vCapture` writes its line only on success). The same absence has two other causes: a time limit that is too short
(frame 600 is not reached in 30 s with the movies), or a scripted `quit` before the frame. **The symptom**: no "captured"
line. **The defense**: `mkdir -p` beforehand, and look for the line.

### Pitfall 5 — three frame counters

| where | counts | example seen |
|---|---|---|
| `[vulkan] frame N` (`R3_RENDER_STATS`) | everything the backend presents, **movies included** | 780 "fps" during a movie, 1 draw per frame |
| `[d3d] frame N` (`R3_RENDER_CAPTURE`, `R3_D3D_STATS`) | the `Present` calls of the game | the title screen at frame 600 |
| `[script] …, frame N` (`R3_INPUT_SCRIPT`) | the event pumps | `frame 655` at 15 s: a number close to the `[d3d]` counter, but not the same |

And the engine frame number (`ulTrameNumber`, lesson 4) **restarts from 0 at each level**. When you cite "frame 600", say
from which counter.

### Pitfall 6 — the same instant is not the same frame

Two identical launches, frame 600 captured twice (lesson 6):

```
écart moyen par canal : 7.2 / 255
luminosité moyenne : 47.4 -> 47.7
```

The camera of the title screen advances with real time; the machine, under load, does not render at the same pace from
one launch to the next. Before comparing two images, measure the difference between two references; take a measurement
that this noise does not dominate, or a fixed scene (a 2D menu, an imposed position).

## And those you only need to know about

* **"level checksum doesn't match with fix checksum !!!"**: a bug of the original (Mac data), not of the port. Always look
  up a worrying message in `docs/en/bugs_originaux.md` before fixing it.
* **A green bench at 50 cases**: "nothing seen", not "correct" (lesson 3: a removed fusion passes at 50 cases, fails at
  case 55).
* **"3 cas sans faute sur 1001 tirés"** (3 fault-free cases out of 1,001 drawn): an `OK` that rests on three cases
  (lesson 5). Read the parenthesis, not only the word.
* **The user folder changes the game**: without a save, Continue is disabled and the same script leads elsewhere
  (lesson 8).
* **`run.sh` kills the game**: the reports written at closing time (`R3_RENDER_STATS` of the null backend,
  `R3_SOUND_STATS`) appear only with a scripted `quit`.
* **`build.sh` empties its output folder**: an `R3_USER_DIR` placed inside it disappears at the next build. Keep it
  beside it (`$T/user`).
* **A name marked "supposé"** may be wrong, and two files may name the same value differently (engine mode 9, lesson 4).
* **A local edit changes a neighboring function**: `asmdiff` showed `MTH_fn_vVectorPlaneProjection` (lesson 2) and
  `AI_fn_vFirstInit` (lesson 5) modified by an edit made elsewhere.

## Change

Reproduce pitfall 1 yourself, on lesson 4: add the `[tuto]` trace at the end of `R3GLUE_vSyncHostState`
(`port/glue/r3_glue.c`), rebuild, then restore the file **without** rebuilding, and run:

```
tools/native/build.sh $T/build
git checkout -- port/glue/r3_glue.c
git status --short
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 30 $T/l10a.log R3_NO_VIDEO=1 R3_TUTO_TRAME=1
grep '^\[tuto\]' $T/l10a.log
```

## Verify

`git status --short` shows nothing, and yet:

```
stopped after 30 s
[tuto] trame 0 niveau  mode 1
[tuto] trame 300 niveau menumap mode 9
[tuto] trame 600 niveau menumap mode 9
[tuto] trame 900 niveau menumap mode 9
[tuto] trame 1200 niveau menumap mode 9
```

Rebuild, run the same command again into `$T/l10b.log`, and count:

```
tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 30 $T/l10b.log R3_NO_VIDEO=1 R3_TUTO_TRAME=1
grep -c '^\[tuto\]' $T/l10b.log
```

```
0
```

Five lines before, zero after: this is the written proof that your rollback is complete. Note in passing that, without
`R3_LEVEL`, the game stays in `menumap`, in mode 9 from the title screen on.

## Undo

```
git status --short
tools/native/build.sh $T/build
```

Nothing in the repository, an executable that corresponds to the repository. The logs of this lesson (`$T/*.log`) can go
with the rest of `$T` at the end of the course.
