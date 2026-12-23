# Working on Rayman 3 by hand — a course

*[Version française](../README.md)*

This course is for **changing the project yourself**: finding where a behavior lives, reading the function of the original
that carries it, making the change, seeing it in the native game, and proving it at the bench. Each lesson fits in one
session, and each exercise is a real change that you make, compile, observe, then undo.

The project is a **functional decompilation** of Rayman 3 in its Mac version 1.0.2 (PowerPC, 2003): ordinary C, verified
function by function against the emulated original executable, and an arm64 **native port** of that same C (SDL3 for the
window and the input, Vulkan through MoltenVK for the rendering, FFmpeg for the movies).

**Who it is for:** someone who knows C (pointers, structures, preprocessor, linking) and the shell, and nothing about
Rayman 3, its engine or this repository. You will not have to read PowerPC assembly to follow the course: when a lesson
relies on the original, it makes you count or spot things, not decipher them.

**What it is not:**
- neither the book, `../book/`, which tells the story of the engine and the port in order, to be read;
- nor the manual, `../manual/`, which describes the tools and the options, to be consulted.

Here, you do things: each lesson says what to open, what to run, which line of output to look at, what to change.

## How a lesson is built

Each lesson has the same six parts:

| part | what it gives |
|---|---|
| **Goal** | one sentence: what you can do at the end |
| **Read** | the only files and functions useful to the lesson, in order |
| **Run** | the exact commands, and the lines of output to spot |
| **Change** | a small real change, made by you |
| **Verify** | the proof that the change does what you think: a bench, a listing, an image, a comparison |
| **Undo** | the return to the clean tree, and the proof that it is clean |

The outputs reproduced were obtained by running the commands on the tree of commit `cd3b67b`, on 2026-12-12, on an Apple
Silicon Mac loaded with other work. Only the path of the working folder was replaced by `/tmp/r3tuto`. If your outputs
differ, something has changed: that is already something to understand before continuing. No duration or frame rate cited
here is a reference value: the machine was not idle.

The lessons name **functions and files, not line numbers**: lines move with every commit, names rarely. To go to a
function: `grep -n 'NomDeFonction' fichier`.

## The lessons

| no. | lesson | you will |
|---|---|---|
| 0 | [Installation and first launch](00-installation.md) | check the environment, compile the native game into your folder, run it for 40 s without a window or sound |
| 1 | [The source tree](01-arborescence.md) | know what `src/`, `port/`, `tools/`, `docs/` contain, and follow a name from `src/` to the link |
| 2 | [Reading a function](02-lire-une-fonction.md) | go from an address of the original to its C version, and read what the address comment promises |
| 3 | [Proving a function at the bench](03-prouver-au-banc.md) | run `difftest2.py`, break a floating-point fusion, see the bench see nothing at 50 cases then find it at 3,000 |
| 4 | [The engine frame](04-la-trame.md) | follow an engine frame from `fn_v_EngMain_MainLoop` to `fn_vOneTrame`, add a debugging trace in the glue |
| 5 | [The AI: a procedure from the table](05-ia-procedures.md) | list the procedures the title screen plays, and prove that your trace does not touch the bench's code |
| 6 | [Rendering](06-rendu.md) | read the Direct3D 8 listing, find the light map stage, break `MODULATE2X` in the shader and measure it |
| 7 | [Sound](07-son.md) | follow a sound request to its named event, and break the ADPCM decoder under `sndtest` |
| 8 | [Scripted input and captures](08-entrees-captures.md) | drive the menus with `R3_INPUT_SCRIPT`, capture frames with `R3_RENDER_CAPTURE` |
| 9 | [A backend in `port/`](09-un-dorsal.md) | write a rendering backend, select it at build time, and check the rule on platform calls |
| 10 | [The pitfalls](10-les-pieges.md) | recognize by their symptom the errors that have already cost time here |
| 11 | [Synthesis](11-synthese.md) | find what the game's AI does when you leave the title screen, from the key to the name of the procedure |

## Four rules before starting

1. **The game data and the emulated environment are read-only.** `$R3ENV` (Mac OS X root, installed game, PC version) is
   mounted with `-readonly`; nothing in this course writes to it. The saves (`*.sav`) and the shared folders `build/jeu`,
   `build/play_user`, `build/asmsnap` are not yours: the course never touches them.
2. **Everything you produce goes into your working folder**, outside the repository: `T=/tmp/r3tuto` throughout the
   course. Executable, logs, captures, the game's user folder, the bench build.
3. **The game is launched only through `tools/native/run.sh`**, limited in seconds, without a window and without sound by
   default, with `R3_NATIVE_OUT=$T/build` and `R3_USER_DIR=$T/user`. One launch at a time.
4. **Undoing means restoring the file AND rebuilding.** `git diff` must be empty at the end of each lesson, and the
   executable of `$T/build` must again correspond to the tree: a binary built before the rollback keeps your change
   (lesson 10).

The course addresses its reader informally. The names of functions, addresses and events cited come from the game or from
its executable; no line of assembly, no data or image of the game is reproduced in these pages.
