# The rayman3-source-port manual

*[Version française](../README.md)*

**How *Rayman 3: Hoodlum Havoc* (Ubisoft, 2003) works in its Mac version 1.0.2 for PowerPC, and how the
`rayman3-source-port` project decompiles it to C, then ports that C to modern systems.**

Two registers, side by side, in each chapter:

* **In brief**: everyday language. No address, no hexadecimal, no field offset. For readers who want to understand the
  machine without modifying it.
* **In detail**: the technical account, with the structures, the constants, and the name of the function of the original
  (with its address in the code section of the Mac fragment, when the documents give it) that establishes each point.

Then, in each chapter, two sections that count as much as the prose: **Where it lives** (the files of the repository, on
the game side and on the port side) and **What is not established**, because a manual that describes only what is known
gives the impression that everything is.

---

## The first rule: this document is regenerated ONLY on explicit request

**Do not update `manual/` in passing, on the occasion of other work.** Not when a function is verified, not when a
format is understood, not when a chapter looks outdated, not "while we're at it". The manual is a **snapshot taken on
request**: its value is that it gives a coherent picture of one moment, and not a surface that drifts one paragraph at a
time.

A commit that modifies `src/`, `port/`, `tools/`, `include/` or `docs/` **must not touch `manual/`**. If a chapter gets
old, it stays old; the date of the snapshot, below, is what tells the reader.

To regenerate, it must be asked for in so many words, for example:

> *"regenerate the manual"* · *"update manual/en/08-le-rendu.md"* · *"redo the chapter on evidence of the
> manual"*

Any less explicit request is not a request for regeneration.

---

## This snapshot

| | |
|---|---|
| **Generated on** | 2026-12-12; updated on 2026-12-23 |
| **Repository commit** | `cd70de7` (2026-12-23) for the update; first writing at `cd3b67b`, partial rework at `98ae07e` (2026-12-12) |
| **Sources of the first writing** | `docs/en/decompilation.md`, then `README.md` (all its sections: why the Mac, rppc, environment, tools, Mac and PC data, structures, recompiled code and benches, state); `docs/en/portage_natif.md` by sections (established, loading a level, native skeleton, port layer, native loader and waves 17 to 20, first games played, performance, memory, videos); `docs/en/son_usnd.md`, `docs/en/son_banques.md`, `docs/en/son_hd.md`, `docs/en/son_hd_xbox360.md` (summaries, recommendations, uncertainties); `docs/en/format_sauvegarde.md`, `docs/en/donnees_jeu.md`; `docs/en/format_dbg_hd.md`, `docs/en/hd_xbox360.md`, `docs/en/shaders_hd.md` (useful sections); `docs/en/bugs_originaux.md`; `docs/en/plan_capture.md` and `docs/en/couverture_captures.md` (method, stopping point, summaries); the file headers and comments of `src/` (main, gam, ai, ai_interp, hie, sect, col, cam, dnm, mec, pla, ago, cine, m2d, ipt, ino, gli, gld) and of `port/` (interfaces `r3_render.h`, `r3_sound.h`, `r3_host.h`, `r3_sys.h`, `r3_video.h`, `r3_loader.h`, glue and backends); the tree of `tools/`; the subjects of the last 80 commits (`git log --oneline`) |
| **Sources of the update** | the commits from `98ae07e` to `cd70de7` (`git log`); the sections of `docs/en/portage_natif.md` dated 2026-12-13 and later; `docs/en/plan_ameliorations.md`, `docs/en/packs.md`, `docs/en/pack_vita.md`, `docs/en/xbox_2003.md`, `docs/en/xbox_rendu.md`, `docs/en/hd_niveaux.md`, `docs/en/donnees_jeu.md`, `docs/en/bugs_originaux.md`, `docs/en/decompilation.md`; `README.fr.md`; the build scripts and the settings table (`port/win32_config.c`) |
| **Method of the update** | targeted edits of the thirteen chapters, and not a complete rewrite as "How to regenerate" requires: an outdated sentence may have escaped the rereading. The contradictions found in `docs/` were not settled here |
| **Chapters** | 13 |
| **State of the port** | Built and played on macOS arm64 and PS Vita; Windows x64 experimental, tried under Wine only (`docs/en/portage_natif.md`, "Windows x64"). Confirmed by playing on 2026-12-13: saving and loading, score screen, cutscenes, end of Intro_10. **Not yet tried**: bosses, bonus levels, photo album, worlds after Wood_11 (same document, "Games played"). Last complete suite of the bench: 2,929 functions of the original identical, 3 failures, all explained (`docs/en/decompilation.md`, "Native loader, 2026-12-09 and 10") |

## The rules of this document

These are the rules a regeneration must follow. They exist because the manual is the only document of the repository
that is *derived*, and because a derived document is the most convenient place for a false statement to gain authority.

### 1. Regenerate only on explicit request

Stated above, repeated here because it is the rule most readily broken out of helpfulness.

### 2. The manual is derived, never a source

`docs/` carries the findings. `docs/en/decompilation.md` carries the state of the bench and the history of the waves. The
code (`src/`, `port/`) and its comments carry the decisions. This manual **carries none of that**: it tells it.

* If the manual and a document contradict each other, **the document is right**.
* **Never cite the manual as evidence**, neither in a commit message, nor in a source comment, nor in another document.
* **Never let a finding enter the repository through the manual.** If a regeneration discovers something new, that
  something goes first into `docs/` with its evidence; the manual can tell it only afterwards.

### 3. Each figure carries its source

A number in the manual names the section of the document it comes from. A number without a source is a statement with no
check behind it. If a number cannot be sourced, it is removed rather than rounded.

### 4. Reproduce the uncertainty, not only the result

The documents of the repository grade their findings: "established", "assumed", "to be verified", "to confirm by
playing", "measured on…", "verified at the bench", "verified by graft", "not verified at the bench". **These labels
travel with the statement all the way into the manual.** Putting on the same level a function identical to the bit over
thousands of draws and a role guessed from a name is the only way this document can do harm, because it is read by people
who will not go back to the source.

When a chapter describes what the repository has not settled, it says so in **What is not established**, and chapter 13
gathers them.

### 5. Two registers, in this order, in each chapter

`## En bref` → `## En détail` → `## Où ça vit` → `## Ce qui n'est pas établi`.

The "In brief" part must be readable on its own, by someone who has never opened the repository. It may simplify; it may
not say anything that the detailed part contradicts.

Only exception: chapter 13, which **is** the "not established" section of the whole manual, and therefore stops at
"Where it lives". All the other chapters have the four parts, and an empty "What is not established" section is not allowed:
if a chapter really has nothing open, it says so in one sentence, because "no section" and "nothing open" read the same
and only one of the two is a statement.

### 6. The illustrations are reproducible, or they are existing captures

Two kinds of images, and no third:

* **The captures of the original already tracked in the repository**: the three PNGs of `docs/`
  (`2026-12-04_titre_rppc.png`, `2026-12-04_niveau1_rppc.png`, `2026-12-04_video_ubisoft_rppc.png`), taken in rppc.
  They are cited by their relative path, never copied, cropped or re-encoded into `manual/`.
* **The diagrams**, in Mermaid or in ASCII in a code block: they can be compared as text and redone.

No new image of the game enters `manual/`: it would be proprietary content. No diagram may assert a structure that the
text does not assert.

### 7. It explains; it does not instruct

The build and launch instructions are in `README.fr.md` and in the documents of `docs/`. The manual may show an
environment variable or a command to illustrate a mechanism; it is not a tutorial, and it must not become the place
where people look for how to build.

### 8. Nothing proprietary

No code or assembly copied from the original executable, no game data, no excerpts of the HD shaders. The manual
describes in its own words, as `docs/en/shaders_hd.md` already does. The names of functions and structures and the addresses
are landmarks, not code.

---

## How to regenerate

The procedure, so that two regenerations a year apart produce a document of the same shape:

1. **Read the sources in this order**: `README.fr.md` and `docs/en/decompilation.md` in full; `docs/en/portage_natif.md` section
   by section (`grep -n '^## '`, then `sed -n`), never in one go; then the other documents of `docs/`, by sections;
   finally the headers of the files of `src/` and `port/`, without reading the large files in full.
2. **Take the state of the bench from `docs/en/decompilation.md`**, from the last dated results, and not from a summary,
   including the previous edition of this manual. The last entry of "Status" refers to the last suite results; the most
   recent one is judged by the date, not by its place on the page.
3. **Take the history from `git log --oneline`**, not from a document.
4. **Update the "This snapshot" table**: date, commit, sources read, number of chapters, state of the port.
5. **Run neither the game, nor the bench, nor a build** for a regeneration: they assert nothing about this folder.

A regeneration is a rewrite, not a touch-up: the chapters are derived again from the sources rather than modified in
place. That is what prevents an outdated sentence from surviving three regenerations because nobody reread it.

---

## The chapters

| # | chapter | what it covers |
|---|---|---|
| 1 | [The original](01-l-original.md) | the game, its versions (PC, Mac, HD), why Mac 1.0.2 is the base, and rppc |
| 2 | [Startup and frame loop](02-demarrage-et-trame.md) | from `main` to the first image; the engine modes; what an engine frame is; the frame rate limiters |
| 3 | [The data](03-les-donnees.md) | `.lvl` and `.ptr`, byte order, the Mac/PC differences, the native loader, the archives, the saves |
| 4 | [The AI](04-l-ia.md) | the interpreter of the behavior trees, the tables, the design variables, and the decompilation errors it revealed |
| 5 | [The world](05-le-monde.md) | the hierarchy, the sectors, the collisions, the camera, the dynamics |
| 6 | [The characters](06-les-personnages.md) | the engine object and its blocks, the states and animations, the "always" objects, the AGO effects |
| 7 | [2D menus, cutscenes and videos](07-menus-cinematiques-videos.md) | the menu, the cutscenes and their bars, the startup and end-of-level movies |
| 8 | [Rendering](08-le-rendu.md) | the GLI, the emulated Direct3D 8, IndirectX, the Vulkan backend on MoltenVK, the specialized shaders, performance |
| 9 | [Sound](09-le-son.md) | usnd as seen by the game, the `.hxc` banks, the codecs, the themes, 3D, and the HD sounds |
| 10 | [Input, options and window](10-entrees-options-fenetre.md) | the actions and keywords, DirectInput, the options, full screen, the settings of the port |
| 11 | [The port](11-le-portage.md) | the rule (one abstract interface, one backend per platform), the 64-bit pass, the glue, the memory |
| 12 | [The evidence](12-les-preuves.md) | difftest2, snaptest, the graft, rppc, the captures; what a bench proves and what it does not prove |
| 13 | [Open questions](13-questions-ouvertes.md) | what is not known, what contradicts itself, and what has been ruled out |

---

## License and ownership

The prose follows the regime of the other documents of the repository. The three captures of `docs/` are images of the
original game: they are not ours and are cited here only by their path.
