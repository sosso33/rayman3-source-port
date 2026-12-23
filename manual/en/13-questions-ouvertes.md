# 13. Open questions

*[Version française](../13-questions-ouvertes.md)*

← [Contents](README.md) · previous: [The evidence](12-les-preuves.md)

---

## In brief

This chapter gathers what is not known. It also says what has already been **ruled out**, which is just as useful,
because it avoids doing the same research again.

The project's open questions are of five kinds:

* **the game beyond the first levels**: the native port has been played up to Intro_20 and in a few chosen levels; the
  rest has only been loaded, with Rayman standing still;
* **guessed fields and roles**: many names in the code carry the label "supposé" (assumed), and a few structures are
  known only by their size;
* **what no test bench can check**: dead code, functions the game never calls, and what exists only in the native
  build;
* **things to confirm by playing**: most were confirmed on December 13; two remain, to be compared with the original,
  plus everything that concerns the gamepad on Mac;
* **contradictions between documents**, noted while writing this manual on December 12. They were **settled in
  `docs/`** the same day, each by going back to the data or to the code; this chapter says what came out of it, and
  the chapters that carried the old statements have been aligned.

## In detail

### The game beyond the first levels

* Ten levels from later in the game (Sk8_00, Swamp_60, Sea_10, Mount_50, Tower_40, Knaar_70, Fact_34, Lept_15, Endgame,
  Intro_15) were loaded directly and ran for 35 s each **without crashing**, with Rayman standing still: enemies,
  mechanisms and cutscenes are not covered (`docs/en/portage_natif.md`, "Risks for the rest of the game").
* The most recent fixes were made in Intro_10, Intro_15, Intro_17, Intro_20, Wood_10, Wood_11 and Menu_00; other
  defects of the same type (partial views, hard-coded sizes, incomplete tables) are expected elsewhere (chapter 11).
* The capture steps never played cover the gamepad, the mouse, split screen, mirrors and portals, the special dynamic
  lights, water, heat and grass, the photo mode, the bonus pages, the end of the game (`docs/en/plan_capture.md`,
  "Overview"; most of them "supposé").

### To confirm by playing

According to `docs/en/portage_natif.md` ("First games played"):

* the theme paused when switching to the menu ("to confirm on the original");
* the water reflection of Intro_15 limited to the marked objects ("to confirm on the original", commit `f6cff74`).

**Confirmed by playing** on 2026-12-13 (same document, "Games played"): the end of Intro_10 with Murfy piloted up to
the fork, picking up a missed lum again, grabbing ledges, cutscene voices at a distance, the black bars, the digit
counter and the score screen; and also saving and loading, two of Rayman's powers, the introduction movie.

**Not yet tried natively** (same section): the gamepad, the bosses, the mini-games and bonus levels, the photo album,
the end-of-level movies in their real sequence, the worlds after Wood_11.

### Guessed roles and incomplete structures

* **The engine modes**: their values are those of the original. Mode 9 is "in game": `fn_vChooseTheGoodInit`
  (`src/gam/gam_level.c`) switches to it at the end of each initialization, and `src/main/main.c` now names it that way
  (it used to call it "level change"). Modes 2 (stop, set when exit is requested), 3, 6, 8 and 10 keep "supposé" names
  (chapter 2).
* **The AI**: "supposé" node and value types; unknown targets of nodes 21, 26, 28, 31, 35 and of variables 14 and 23
  (chapter 4).
* **The data**: `GLI_BIG_GLOBALS->ulUnknown5a594`; the dynamics, report and SAI entry blocks known only by their HD
  size; 25 headers with partial views and padding "to be reviewed"; several views of the same structure (sectors,
  cameras, collision objects, cutscenes, memory blocks, microphones) (chapters 3, 5, 6; `docs/en/decompilation.md`,
  "Structures").
* **The sound**: several fields of the banks (flag 4 of the sounds, two reals of the sounds, two fields of the
  events, first real of the random ones; flags 8, 3D volume, 0x10, panning, and 0x20, 3D pitch, are established,
  `docs/en/son_banques.md` §2); how `GetNextPart` proceeds with several parts, never read by hand but executed as is by the
  port's virtual machine, which removes the obstacle (§4.3); the left/right order of stereo on Mac; the bank names of
  procedures 781 and 782; the fine behavior of usnd (channel, semaphores, end function, voice stealing) (chapter 9).
* **The videos**: the role of the boolean of `PlayMovie` (chapter 7).
* **The saves**: the state bits of the levels ("very probably" those of `global save`); the boundary of the levels
  between environments, "supposée" (chapter 3).
* **The Mac port**: the startup order of `CMacGame::Run`; the "slow frame" mode of IndirectX (chapter 2).

### What no test bench checks

* 402 AI functions absent from the data, and 235 functions unreachable in game for other reasons (chapter 12).
* The native-only functions (`VIDSPE_fn_vPlayVideoNow`) and one function written from the assembly and not verified
  (`AGO3_DigitalScoreDisplay_vDesInit`).
* Errors specific to 64 bits, which only the native game and AddressSanitizer reveal.
* The Vulkan rendering, against the original, outside the title screen and the main menu; the GXM rendering is compared
  only with the macOS rendering, on a test scene (chapter 8).

### Open points of the port

* **Loader**: only one transition zone at a time; restoring external pointers without the range test (chapter 3).
* **Memory**: two globals for one address (microphones); GPU memory peak while loading, internal to the Metal driver;
  small blocks (45 MB), "remains to be seen" (chapters 8 and 11).
* **ASan overflows** listed at wave 20, whose current state is not restated (chapter 11).
* **Unsigned `char`** in both builds, to be confirmed against CodeWarrior; **math library**: decision not made
  (chapter 11).
* **Gamepad on Mac**: raw axes of the device, whose mapping remains to be reworked (chapter 10).
* **Rendering**: 3D background of the title screen darker; default normal of a vertex without a normal; tint of the
  stones of Intro_10, whose fix is not confirmed; thin streaks on nearly coplanar faces (chapter 8).
* **Xbox effects**: none is compared with a capture of the console; color correction of the reflections, second screen
  effect and character shaders to be read (`docs/en/xbox_rendu.md` §7).
* **PS Vita**: stutters as long as the shader cache is filling; compressed textures, PlayStation button prompts and
  16:9 loading screens remain to be done in the engine (`docs/en/pack_vita.md`).
* **Platforms**: only macOS arm64 and the PS Vita are played; Windows x64 is built and tried under Wine only, never on
  a real PC, and the Intel Mac version under Rosetta only (`docs/en/portage_natif.md`, "Windows x64" and "Intel Mac").

### Settled since 2026-12-12

* **PC data**: the game starts on a PC installation, without converting anything. The two texture archives are joined
  into one virtual archive, which also contains the light map said to be missing; the absent folders have no effect;
  the images are read like those of the Mac (`docs/en/portage_natif.md`, "PC data"; chapter 3).
* **The frame rate on Mac**: temporary drops to 36 frames per second, due to the original adaptive synchronization, and
  a ceiling at 54, due to macOS sleeps that last too long (same document, "adaptive synchronization" and
  "Built-in profiler").
* **The image stretched in widescreen** ("Widescreen", chapter 8).
* **The right stick** did not rotate the camera: a bug of the original, fixed in the native build only
  (`docs/en/bugs_originaux.md` §1).
* **The level-start theme heard twice** (chapter 9).

### Contradictions between the sources: settled on 2026-12-12

The first writing of this manual (snapshot `cd3b67b`) had noted about fifteen of them. All were settled in `docs/`,
`README.md` (today `docs/en/decompilation.md`) and two code comments by commit `98ae07e`, each one checked again on the
data or the code; none was settled here.

| subject | what is established | where |
|---|---|---|
| number of music themes | 804 programs = 803 level themes (spread over 59 banks, 264 distinct themes, copied into each bank that uses them) + the manager of `themeprog.hxc`; the "799" of Intro_20 was the count of an earlier listing | `docs/en/son_banques.md` §4.3; `docs/en/portage_natif.md`, Intro_20 |
| common template of the themes | not all: 664 follow the template, 97 a one-part variant of 661 bytes, 42 are written by hand (Intro_10 to Intro_20, Sk8, Menu_00, Staff, Tower_40); the virtual machine executes all 803 | `docs/en/son_banques.md` §4.3 |
| 24-bit images of IndirectX | in R, G, B, read as a big-endian word; "B, G, R" was the hypothesis corrected on 2026-12-10 (commit `ef02353`) | `docs/en/bugs_originaux.md` §5 |
| `SND_fn_bIsSoundPlaying` in native | fixed on 2026-12-11 (commit `c1bf221`) | `docs/en/son_usnd.md`, "64-bit port" |
| sound backend, theme VM | `sdl3` backend since 2026-12-10 (and by default in `tools/native/build.sh` since 2026-12-23); theme VM done, exit part on 2026-12-11 | `docs/en/son_usnd.md`; `docs/en/son_banques.md` §6.1 bis |
| `drivers/themeprog.hxc` | identical on Mac and PC; only `themeprog.hxb`, useless to the game, is specific to the Mac | `docs/en/donnees_jeu.md` |
| 44 kHz sounds of the Xbox | 15: the 6 already at 44 kHz on Mac and 9 raised (5 `OI_Diamond*`, `AWb_RiverMedium01`, three `BA_AirSpray`) | `docs/en/son_hd_xbox360.md` |
| sound flags | 8: 3D volume; 0x10: panning (same test on PC); 0x20: 3D pitch; 4 remains open | `docs/en/son_banques.md` §2 and §8 |
| known 64-bit problems | 229 when `check64.py` was created, 237 at the start of wave 15, 6 after it, 3 since wave 18, all in `src/mnc/mnc.c` | `docs/en/decompilation.md`, "64-bit check"; `tools/check64_base.txt` |
| test bench results | last complete suite: 2,929 identical, 3 failures, explained (2026-12-10); waves 21, 22 and the native fixes are verified function by function, without a new suite | `docs/en/decompilation.md`, end of "Status" |
| 64-bit compilation | the header of `docs/en/portage_natif.md` is dated: `src/` compiles and runs natively since wave 15 | `docs/en/portage_natif.md`, header |
| rendering backend | backends `vulkan` (default) and `null`; `gxm` since 2026-12-13, on Vita | header of `port/render/r3_render.h` |
| tracks of the `.bik` files | 1 track, or 5 for the movies with speech (one per language) | `docs/en/donnees_jeu.md` |
| word +0 of a level's header | `PLD_tdstLevelHeader.ulFixChecksum`, never equal to the checksum of the fix in the Mac levels (message without consequence) | `docs/en/donnees_jeu.md`; `docs/en/bugs_originaux.md`, "Game data" |
| failure of `MEC_fn_vDynamicComputeAbsoluteMatrix` | uninitialized memory of the original (`MAT_fn_vCompose`, type drawn at random by the bench); the "not established" note of wave 5 is annotated | `docs/en/decompilation.md`; `docs/en/bugs_originaux.md` |
| engine modes | 9 = in game; `src/main/main.c` corrected (macro name only, value unchanged) | `src/main/main.c`, `src/gam/gam_level.c` |

The chapters that reported them (2, 3, 5, 7, 8, 9, 11 and 12) were regenerated at the same commit: their
"What is not established" passages no longer list them, and their "In detail" sections give the established answer.

### What has been ruled out

These leads were examined and closed; reopening them would take a new fact.

* **The recorded demos** do not play on the title screen: it is a video; the demo system is dead code in the shipped
  version (`docs/en/couverture_captures.md`).
* **The `-level:` option** has no effect on Mac: the Mac port does not fill in the command line
  (`docs/en/decompilation.md`).
* **The `ani%d` animation banks** exist neither on Mac nor on PC (`docs/en/portage_natif.md`, wave 18).
* **The 149 null function pointers** of the native tables all have no effect (`docs/en/portage_natif.md`, "Risks for the rest of the game").
* **The `PREMODULATE` and `BUMPENVMAP` texture operations** are never requested by the game (same section).
* **The ERM 73 warning of Knaar_70** comes from the data, not from the port, and does nothing other than in the original
  (same section).
* **The single microphone** is not the cause of the silent voices at a distance (`docs/en/portage_natif.md`,
  "Cinematic voice silent at a distance").
* **Emulating the rounding of the D24 depth** was not necessary for the flickering surfaces: it was the draw mask
  (same document, "Incomplete water reflection and flickering duplicate surfaces").
* **16-bit textures to save memory**: lead closed on Mac, where the loaded textures are 24- and 32-bit
  (`docs/en/portage_natif.md`, "Memory"), but **reopened and followed on the Vita**, with the game's 16-bit mode.
* **Pinning the threads to cores of the Vita**: first blamed for a regression, without effect in reality; left as a
  setting (same document, "render thread").
* **ARM mode instead of Thumb** on the Vita: slower, 24.63 ms against 23.81 ("Smoothness on Vita, first pass").
* **Returning freed memory to the system** after a load, on macOS: no effect ("Memory, second pass").
* **The level set of the HD version**: small gain, kept as an experimental option (`docs/en/hd_niveaux.md`, chapter 11).
* **The Xbox 360 sounds as an "HD" source**: no bandwidth gain over the Mac (`docs/en/son_hd_xbox360.md`); the 2003 Xbox
  gives none either (`docs/en/xbox_2003.md` §4).
* **Object names in the HD `.dbg` files**: there are none; the names are in the HD `.lvl` files
  (`docs/en/format_dbg_hd.md`).
* **Several "bugs of the original"** were inverted conditions in the C: `COL_fn_vAddInStaticCollisionTable`,
  `fn_p_st3DProc` (wave 6), `TFMT_pszReadNextChar` (audit), the ceiling block of `MEC_fn_vGiObstacleManagement`
  (wave 10). Two other entries were wrong (`DEMO_fn_vLoadFromFile`, `fn_iAppendKey`) (`docs/en/decompilation.md`;
  `docs/en/bugs_originaux.md`, "Withdrawn entries").
* **The strategy of 32-bit handles** for the data (zones in an arena of less than 4 GB) was ruled out in favor of
  hybrid translation at load time (`docs/en/portage_natif.md` §4).

## Where it lives

| | |
|---|---|
| the uncertainties of each subject | `docs/en/portage_natif.md` ("To be checked", open problems of wave 20, "Risks for the rest of the game"), `docs/en/son_usnd.md` ("Differences and uncertainties"), `docs/en/son_banques.md` §8, `docs/en/son_hd.md` §7, `docs/en/son_hd_xbox360.md` §7, `docs/en/hd_xbox360.md` §7, `docs/en/format_dbg_hd.md` §6, `docs/en/format_sauvegarde.md` ("Progression"), `docs/en/xbox_rendu.md` §7, `docs/en/plan_ameliorations.md` §7, `docs/en/pack_vita.md` ("Later") |
| what cannot be verified | `docs/en/plan_capture.md` ("Unreachable in game"), `docs/en/couverture_captures.md`, `build/a_verifier.tsv` |
| the bugs of the original and the withdrawn entries | `docs/en/bugs_originaux.md` |
| the history of the fixes | `docs/en/decompilation.md` ("Bench on real game states", "Status"), `git log` |
| the "supposé" names | the comments of `src/` (search for the word "supposé") |
