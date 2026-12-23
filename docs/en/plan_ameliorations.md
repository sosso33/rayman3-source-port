# Plan: simple improvements, restored and remaster mode (2026-12-13, revised on 2026-12-14, statuses updated on 2026-12-23)

*[Version française](../plan_ameliorations.md)*

**Goal.** Plan, without enabling anything by default, the options that will come once the base game is stable, on the
model of OMK: the exact game by default, then **simple improvements** (disabled by default), then a
**remaster mode** with packs. This plan says what can be taken from the other versions, what can be added, and in
what order. Status on 23 December: widescreen, free resolution, PC, Xbox and HD videos done; replacement textures
from packs done; "restored": grading, glow, blurred reflections, cage outlines and drops on the lens done;
HD level set converted, experimental. The rest is to do (§6).

**Rules that do not change.**
- Nothing from Ubisoft in the repository: no textures, no sounds, no videos, no HD shaders, no code from third-party mods. The
  packs are **imported from the user's own copies**, by a tool, to a local cache of the user's
  (never in the scratchpad, never in `build/` alone: what is produced for the user must survive).
- Do not mix the **levels** of different versions **file by file** (a level points into its
  `fix`): the media (textures, sounds, videos) are substituted by name; a **complete HD level set** (fix
  included) goes through a separate loader (§4.5), acceptable if the gain justifies the code.
- The data of the other versions (HD, Xbox 2003, PC) is **read in place** in the user's extraction
  (`XboxDataDir`, `PCVideosDir`…) or imported into their cache; their executables are read as a reference (outside the
  repository), our code is written in our own words.
- Each option: a key in `Rayman3Port.ini`, faithful value by default, can be forced with `--set`, documented with
  its limits and a pair of faithful/improved captures.
- It must be possible for the heavy options to be absent from a platform (Vita: GXM, little memory).

## 1. What the sources contain

| Source | What it brings | Reusable | Study |
|---|---|---|---|
| **Mac 1.0.2** (base) | levels from Dec. 2003, menus in 512×384; textures = those of the PC, except 108 whose transparent areas are filled by extending the colors (no dark fringe when filtering); same mipmaps as the PC | base of everything | `donnees_jeu.md`, `xbox_2003.md` §3 |
| **PC (GOG)** | Bink videos 320×400, better than the Mac | already connected (`PCVideosDir`) | `portage_natif.md` "Videos" |
| **Better Rayman 3** (Inno installer, mod by RibShark) | according to its strings: widescreen fix (`Rayman3.WidescreenFix`), `dinput8` driver that presents an XInput controller as a DirectInput device (sticks, triggers, buttons), `d3d8` → `d3d9` (dxwrapper), settings tool: resolution, texture quality and compression, trilinear, language, **camera axis inversion**, **dead zone**, video quality; warns that TnL breaks textures | **ideas only** (binary patches of the PC exe); widescreen already done on our side | below |
| **Better Rayman 3 HD** (pack by MadderX3M, v1.1.0, 2.7 GB uncompressed) | 2,044 `.gf` images arranged like `tex32_1.cnt`/`tex32_2.cnt` (same files in both), plus `vignette.cnt` (33: loading screens `loadingb_01…08`, title, logo, `FRANCAIS`); "Rayman HD for PC v2.1" + 4K packs; sizes mostly 512 to 1,024, 67 at 2,048, 9 at 3,840; GF headers 32-bit (1,155) and 24-bit (889); contains `._*` files (macOS metadata) to be ignored | **yes**: first texture pack of the remaster | below |
| **Rayman 3 HD PS3** (decrypted trial) | 2,528 DDS (1,458 used, mostly 512), Bink videos 1280×720, ATRAC3 48 kHz sounds (bandwidth ≈ 15 kHz), HLSL/Cg shaders, `.dbg` | textures, videos, **sounds** (only HD source), algorithms of the effects | `format_dbg_hd.md`, `shaders_hd.md`, `son_hd.md` |
| **Rayman 3 HD Xbox 360** | same textures/videos as the PS3, but **intact** files (the copies of the PS3 demo, shaders included, have the end of each file damaged); `Default.xex` decrypted (PowerPC, outside the repository: `xbox360/Default.exe`), reference for the HD engine; 4-cascade shadow; exact list of the textures used per level; 12 achievements (`ACH_*.png`, `ArcadeInfo.xml`); XMA2 sounds, no gain | videos and textures (clean copy), design of the shadows | `hd_xbox360.md`, `son_hd_xbox360.md` |
| **Content specific to the HD version** | `artbook/` (34 images), `keygendoors/`, controller prompts `controller_x360_*`, `controller_ps3`, menus `mnu_gen_*`/`mnu_xb512_*` per language, loading screen with a bar | images only; the logic (gallery, achievements) is not in our code | to be inventoried |
| **Xbox 2003 effects**, described in the comments of the HD shaders | Glow/AutoGlow, Mirrors (blurred reflection), water relief (`texbem`), outlines, blur, black and white | rewrite on our side, as "restored" | `shaders_hd.md` §3.5 |
| **Xbox 2003** (`Rayman 3 - Hoodlum Havoc (Europe)…/extracted`) | 59 `.spc` files, one per level: RGB grading of the baked lighting, 2 glow settings, list of the luminous textures (65 distinct active ones); **177 textures twice as fine as on PC/Mac** (same drawing, DXT without mipmaps); `Default.xbe` (x86, readable); compiled shaders `.xpu`/`.xvu` (nothing more than the HD sources) | grading per level ("restored"), glow list, ×2 textures | `shaders_hd.md` §6, `xbox_2003.md` |

What **is not reused**: the executables (HD, PC, mods), the shaders as they are (rewritten in GLSL, in
our own words), the Better Rayman 3 DLLs. The HD levels do not mix **file by file** with those of the Mac
(a level points into its `fix`); loading **a complete HD level set** (fix included) is another question,
still open: see §4.5.

## 2. Already done or nearly

| Feature | Status |
|---|---|
| Free resolution up to 4K | done (`Width`/`Height`), 4K at 60 fps on M3 |
| "Hor+" widescreen, 2D kept in 4:3 | done; `Stretch2D=1` restores the original stretching |
| PC Bink videos in place of the Mac movies | done (`PCVideosDir`, `VideoSource=mac`) |
| Trilinear | option of the game (`TriLinear`) |
| Free frame rate, adaptive sync | engine in real time; frame rate above 60 fps **not validated** for the logic |
| 3D sound, animation interpolation near the camera | in the engine |
| Complete PC data | done (`R3_DATA_DIR`, merged `.cnt`) |
| Back buffer separate from the swapchain image | done: base for the internal resolution and the full-screen passes |
| Xbox grading of the baked lighting (restored) | done: `XboxGrading=1`, `XboxDataDir` (§4.3) |
| Loading of an HD level (mount_4x, HD fix and menumap) | prototype: `tools/loader/hd_to_mac.py` (§4.5) |

## 3. Tier 1: simple improvements (`[Ameliorations]`, all at 0 by default)

Sorted by gain/cost ratio. "S" = a few hours, "M" = one or two days, "L" = study first.

| Option | Cost | How | Limits |
|---|---|---|---|
| `Anisotropy` (1–16) | S | field of `VkSamplerCreateInfo` | none |
| `MSAA` (1/2/4/8) | S–M | multisampled target resolved at the end of the pass; **alpha-to-coverage** for alpha-tested foliage | GPU cost; the `discard` of the alpha test must still be kept outside coverage |
| `RenderScale` (0.5–2) | S | internal resolution ≠ window, scaling at presentation (the back buffer already is) | 2D to be composited at the final size to stay sharp |
| `UIFilter` | S | linear filtering of the 2D bitmaps (fonts, counter) instead of nearest | may bleed on raster fonts |
| `Mipmaps` (generated) | S | useful only for imported textures (Xbox ×2 without mipmaps, packs): Mac and PC already have a complete chain (5 to 9 levels, identical) | none for the original data |
| `Gamma`, `Saturation`, `RedCorrection` | S | final full-screen pass (`redcorrection` formula of the HD version described in `shaders_hd.md`) | requires the pass chain (§5) |
| `SkipLogos` | S | skip Ubi/Feral/Zonic at startup | none |
| SDL3 controller: `InvertCameraX/Y`, `DeadZone`, `Rumble` | M | inspired by Better Rayman 3; vibration through the FFB/IPT functions of the game | first list the IPT force-feedback calls |
| `ButtonPrompts` (keyboard / Xbox / PlayStation) | M | replace the prompt textures with those of the user (HD images `controller_*` imported) | depends on the import (tier 2) |
| `AA=FXAA/SMAA` | M | full-screen pass; SMAA 1x replaces the MLAA of the HD version (free tables) | pass chain (§5) |
| `SoftParticles` | M | bind the depth during the transparent draws, fade by difference (`c_noov_soft`) | readable depth (§5) |
| `HUDAnchor` (edges in 16:9) | L | anchor counter/gauges to the edges instead of the centered 4:3 | the 2D and the superimposed 3D objects share a space: to be done element by element |
| `FrameRate` 120/144 | L | first measure the logic (jumps, physics, AI, camera) at 60/120/144 fps | risk of different behaviors: leave 60 by default |
| `AnimSmoothing` (interpolation at any distance) | L | force the interpolation of the keys that the engine cuts off in the distance | find the distance criterion in the engine |
| `DrawDistance` | L | widen the activation of the sectors or the level-of-detail distances | may wake up objects that the AI assumes are off |

## 4. Tier 2: remaster mode (`[Remaster]`, `Dir=` the cache folder, all at 0 except preset)

### 4.1 Data packs (substitution by name)

1. **Textures.** Order of priority, the first one found wins: the user's pack (free folder) → Better
   Rayman 3 HD → HD textures (PS3 or Xbox, converted) → game data.
   - Single hook: where a GF image is read from a `.cnt` (`port/r3_cnt.c`, `R3_fopen`), first look for
     `<Dir>/textures/<chemin dans l'archive>` (case ignored).
   - **Keep the original dimensions in the structures of the game** (`GLI`: width, height, UV, sprites in
     pixels); only the image sent to the GPU is larger. To be checked on the 2D bitmaps and the fonts, which
     may depend on the size in pixels.
   - Alpha: check that the alpha test threshold and the edges of the foliage hold up after enlargement.
   - Memory: 2.7 GB of pack. Compress at import (BC7/BC3 on a computer) into the cache, mipmaps included.
     Out of reach for the Vita.
   - Tool `tools/remaster/import_textures.py`: reads the pack (ignoring `._*`), the PS3 DDS files or the Xbox
     `.btf`/`.bhf` files (level 0 byte-swapped, `hd_xbox360.md` §3), writes the cache and a report (textures covered, missing,
     sizes).
   - Check: compare pack textures and originals (size, cropping, flips such as `lan_backsky01`),
     and make one faithful/remaster contact sheet per world.
2. **Interface and fonts.** `polices.gf`, `engmenu.gf`, `texts/typoray3` from the pack or the HD version; HD menus per language
   if their layout matches the Mac menus (to be checked image by image: the HD version redid some menus).
3. **Loading screens.** `vignette.cnt` from the pack (`loadingb_01…08`, title); otherwise HD screens.
4. **HD videos.** The 12 Bink 1280×720 files (preferably the Xbox copy: intact files) replace the movies of the same
   name; the others stay PC. The ffmpeg player already reads them; check the order of the 5 language tracks.
5. **HD sounds.** Detailed plan in `son_hd.md` §6: import ATRAC3 → FLAC 48 kHz into the cache, substitution of
   the sample only, markers kept from the Mac, 17 sounds of different length left to the Mac.

**Combined pack (possible, not mandatory).** A script assembles, from the copies that the user points it to
(Mac, PC, Xbox 2003, HD Xbox 360/PS3, Better Rayman 3 HD), a single pack written to their folder (never to the
repository), with a report of the origin of each file. Benefit: a single folder to give to the game, choices made once
(priorities, checks of size, format and orientation). Sources per element, according to the comparisons of
14 December (`xbox_2003.md`, `hd_xbox360.md`, `son_hd.md`, `son_hd_xbox360.md`):

| Element | Faithful (base) | Restored | Remaster (first one found) | Notes |
|---|---|---|---|---|
| Levels (`.lvl`/`.ptr`, fix) | Mac (Dec. 2003) | — | Mac; complete HD set later (§4.5) | never mixed file by file |
| Settings per level | — | Xbox 2003 `.spc` (grading, glow, luminous textures) | same | read in place, already connected (`XboxDataDir`) |
| Level textures (1,399 names) | Mac (= PC, same mipmaps, transparent areas filled) | Mac + **177 Xbox ×2 textures** (mostly characters) | Better Rayman 3 HD (1,225 larger, uncompressed) → HD (DDS) → Xbox ×2 → Mac | same drawing everywhere; at import: orientation checked (some HD DDS files flipped), filling under zero alpha like the Mac, mipmaps computed, BC7/BC3 compression |
| Menu icons (`menu\mnu_*`, 128) | Mac | Mac (Xbox identical) | Better Rayman 3 HD (512) → HD (128 to 512) → Mac | |
| Menu frame `mnu_gen` | Mac (`menupc`, 512) | Mac | HD (1,024) or Better Rayman 3 HD (1,024) | to be compared by eye: identical layout required |
| Fonts (`typoray3`, `polices`, `alphabet`, `font1`) | Mac | Mac | HD (`typoray3` 512) → Mac | `polices` and `alphabet`: same size everywhere |
| HUD (`l1`…`l5`, `engmenu`, `overlight`) | Mac | Mac | Mac (no finer source) | |
| Loading screens (`loadingb_01…08`, 640×480) | Mac | Mac | Mac; **option**: Better Rayman 3 HD (3,840×2,160, **redrawn** in 16:9) or single HD background (1,280×720 + bar) | the pack does not enlarge: it replaces with new images |
| Title screen `Rayman3_xx` | Mac (640×480) | Mac | HD (1,280×720, per language) | |
| Videos | PC Bink 320×400 (better than the Mac 320×240) | **Xbox 2003** 640×480 WMV2, uncompressed PCM sound 44.1 kHz, 5 languages | HD 1,280×720 (12 movies, intact Xbox 360 copy) → Xbox 2003 640×480 (the other 9: `balloon`, `brkplier`, `bulb`, `crzplier`, `hammer`, `harry`, `james`, `satyr`, `toilet`) → PC | different edits: intro 165.8 s (PC/Mac), 158.4 s (Xbox), 156.7 s (HD); 25 fps (Xbox, PC) versus 30 (Mac, HD); a movie is taken whole (picture and language tracks from the same source) |
| Sounds | Mac (16-bit PCM in memory, Ubi ADPCM streamed, 11/22 kHz) | Mac | PS3 (ATRAC3 48 kHz, plan `son_hd.md` §6, 17 sounds of different length left to the Mac) | Xbox 2003 (Xbox ADPCM, same frequencies, in-memory sounds compressed) and Xbox 360 (XMA, same frequencies): nothing better |
| Shaders, effects | our rendering | our rewrites of the Xbox effects | same | nothing from Ubisoft is copied |

Tool: `tools/pack/r3pack.py`, instructions and checks in `packs.md` (choice of the byte order of the levels). The combined pack is mostly worthwhile for the textures and the videos, where several sources overlap; for the rest
(a single useful source per element), reading in place is enough.

### 4.2 Advanced effects

| Effect | Source of the algorithm | Cost |
|---|---|---|
| Dynamic cascaded shadows (2–4 slices, PCF) | `ShadowMap` Xbox 360 (`shaders_hd.md` §4.2) | L: depth pass of the characters (`GLI_g_bSendingACharacter`), main light of the sector |
| Bloom / Glow | `GlowSimple`, Xbox 2003 Glow | M |
| Blurred mirror reflections, water relief | `Mirrors`, `effect1` Xbox 2003 | L: find the material flags (`ulReflectionType`) |
| Ambient occlusion, per-pixel lighting | none (new creation) | L: the lighting is baked into the vertices |

### 4.3 "Restored" (separate: neither improvement nor remaster)

What the 2003 Xbox version did and the PC/Mac does not have. As in OMK, it is the original intent of
another version, disabled by default. Sources: the `.spc` files and `Default.xbe` of the Xbox, the HD shaders (which
carry over those of 2003), the HD `Default.xex` (`shaders_hd.md` §3.5 and §6).

| Element | Status | What is needed |
|---|---|---|
| **Grading of the baked lighting**: fixed TSL adjustment (L' = 0.85 L + 10/255, S' = 1.4 S) then R, G, B curves from the `.spc` of the level | **done** (`XboxGrading`, `XboxDataDir`, `port/glue/r3_xbox_grading.c`), checked on mount_4x | compare with a capture of the real Xbox; reproduce the Xbox conversion of the objects (squared components) if the difference is visible |
| **Glow / AutoGlow** on the textures listed in the `.spc` files (flag 0x8000), `[Glow]` settings of the level | **done** (`XboxGlow`, `port/render/common/r3_fx.c`; `xbox_rendu.md` §3) | compare with a capture of the real Xbox |
| **Blurred mirrors** (`Mirrors`) | **done** for the blur (`XboxMirrorBlur`; `xbox_rendu.md` §5) | color correction constants of the Xbox to be read (neutral for now) |
| **`effect1`, `texbem`** | **done** (`XboxLensDrops`): these are drops on the lens, not a water distortion (`xbox_rendu.md` §4.2) | nothing for the `waterfx` water, which the Mac engine already does; `_heatfx` heat: no level uses it |
| Full-screen effects of the sequences (blur, black and white, gray, negative, outlines) | **partly** (`XboxScreenFx`): outlines when the cages are freed; gray, black and white and negative written, not yet triggered by the game | the other types launched by the scripts (blur, adjustable effect, second effect: `xbox_rendu.md` §4.3 and §7) |
| **Finer Xbox textures**: 177 textures (mostly characters) at 256 instead of 128 on PC/Mac | **done** by the packs (profile `restaure` of `r3pack.py`, `packs.md`) | — |

### 4.4 HD content (last, optional)

Art gallery (`artbook`, 34 images) and achievements (12): only the images exist on the user's side; menus and
conditions would have to be written on our side. Useful only if a bonus menu of the port sees the light of day.

### 4.5 Complete HD level set (to be studied)

Same engine, same relocated format (`format_dbg_hd.md` §2). Known differences: 5 types with an additional name buffer
(states, behaviors, animations, sectors, cinematics), textures in DDS (DXT1/5), ~17 % of the AI models
altered, different allocation order, different `fix`. Source: the **Xbox 360** copy (intact files; the
PS3 copy has the end of each file damaged).

Possible gains: HD textures in their native place (no more question of dimensions), interface and menus designed for
16:9, 2012 fixes in the scripts. Main risk: HD scripts that call AI functions,
procedures or fields absent from the Mac code (achievements, leaderboards, console controllers). Reduced risk: the
Xbox 360 `Default.xex` can be decrypted with the user's tools, and it is big-endian PowerPC like the
Mac; it becomes the reference for these functions (read only, executable and disassembly outside the repository, our
code written in our own words). Probably without symbols: matching with the Mac functions named by the AI
tables (same order expected, additional HD entries), the strings and the calls.

Measurements to make before deciding:
1. sizes of the 242 types of the `.dbg` against our headers: exact list of the layouts to translate differently;
2. identifiers of AI functions, procedures, conditions and fields used by the HD levels and absent from the
   Mac tables (`tools/ai_usage.py` applied to the HD data);
3. nature of the AI alterations (comparison of the trees matched by `tools/hd/noms.py`): fixes, console
   adaptations, new content;
4. what `fix` and the HD menus reference (screen size 1280×720, controller prompts, sounds absent from the Mac).

**Results of measurements 1 and 2 (2026-12-14, Xbox 360 data, 115 zones).**

*AI* (`tools/hd/ia_hd.py`, output `build/hd/ia_hd.json`). HD nodes located exactly by the `.dbg`, Mac nodes
by walk.py; trees of the same shape, unique in their zone, compared parameter by parameter.
- **Identical** numbering for the keywords, conditions, operators, functions, meta-actions and fields
  (more than 350,000 nodes compared, no difference). No new node type.
- Procedures: **one procedure inserted at identifier 97** (group handled by `fn_p_stMiscProcedure`); any
  Mac identifier ≥ 97 is worth +1 in HD. An HD loader must adjust these identifiers (or the table must be extended).
- **New in HD: 3 procedures, 1 function.**
  - HD procedure 97: 1 call (raz_map);
  - HD procedures 877 and 878, after the end of the Mac table: 68 and 136 calls in 35 and 49 zones, with
    constant arguments (877: 10 and a sound event or a variable; 878: 2 to 6, then a perso or a
    variable). Most likely the achievements and statistics, to be confirmed in `Default.xex`;
  - function 451, empty in the Mac table: 2 calls (fix, menumap).
- 2 procedures that the Mac table contains without any Mac level using them are used in HD (Mac ids 100 in
  fix, 207 `fn_p_SetMechanicSpeedVector` in raz_map); Mac procedure 684 (4 calls in fix) disappears.

*Layouts* (`tools/hd/tailles_hd.py`, output `build/hd/tailles_hd.json`; matching by name, checked against
the instance counts per zone, then manual verification of the main remaining types).
- Same sizes for everything else verified: objects, materials, lights, transformations, octree, graphs,
  waypoints, animations (frames, channels, quaternions, NTTO), geometry, minds, families, IPO…
- Different sizes, therefore layouts to translate differently: `State` (+80), `Comport` (+256), `Anim3d` (+80),
  `Sector` (+252), `Cine` (+224) [debug names]; `Texture` 336 versus 204; `TxtFont` 4,836 versus
  4,786; `ColIndexedTriangles` 36 versus 32 (to be confirmed); `ZdxList` 16 versus 12 (perhaps another type).
  The same size does not prove the same layout: to be checked at loading (as for the PC data).
- **The content differs too**: the sizes of the levels are not explained by these types. Examples: mount_4x has
  the same geometry (indices, colors, UV, animation keys identical to within a few bytes) but a recomputed collision
  octree (the collision geometry itself changes only in a few levels: measurements 3 and following, below);
  snipe_00 +54 %, fact_22 +26 %, menumap +20 %, intro_10 +11 %;
  most of the levels −5 to −8 %. An HD level set is therefore different content: no possible comparison
  with the Mac captures, verification by playing.

**Loading prototype: HD mount_4x in the native port (2026-12-14).** The HD level (with the HD fix and the
HD menumap, which the game loads before it) loads and plays for 60 s without error; image on screen similar to the Mac
(textures taken from the Mac archives by name). Chain:
1. `walk.py ZONE --hd` (layouts `tools/loader/hd_layouts.py`): fix, menumap, mount_4x and transitions typed at
   **100 %**; `tools/loader/hd_check.py ZONE`: each typed target falls at the start of a `.dbg` allocation of the right
   type (HD oracle).
2. `tools/loader/hd_to_mac.py NIVEAU`: converts the HD zones to the Mac layout (`build/hd_mac/`, outside the repository);
   the existing loader reads them without change: `walk.py --data=…` 99.7 % (the rest: materials that became
   orphans), `translate.py` 0 errors, C loader (`ldrtest`) **identical byte for byte** to the reference.
3. Differences found along the way, in addition to those measured above:
   - directory of the fix: 66 debug entries instead of 64, second set of fonts (FontRay, FontPADRay),
     video list of 264 bytes, 207 text handles and 100 menu materials (controllers, leaderboards, art
     gallery inserted: tables put back in Mac order by matching names and numbers); the HD levels
     write into this material table, the Mac does not;
   - fonts: 50-byte name before each `TXT_tdstFont`;
   - collision triangles: 4 bytes at the end (36 instead of 32);
   - octree face lists: **little-endian** 16-bit count (the only data seen that is not byte-swapped);
   - offsets of the sound events (not relocated) to be adjusted;
   - AI function 451 (after the end marker of the Mac table) and procedures 97, 877, 878: replaced by
     empty dummy entries (the native build skips the call);
   - no edge list per face (`d_xListOfFacesEdges`): the original shadow volumes have no data;
     guard added in the native build (`src/gli/gli_v7.c`, `#ifdef R3_NATIVE`), character shadows absent.
4. Limits of the prototype: menu texts unreadable (HD fonts and text handles), HD menus not carried over,
   approximate matching of the texts, Mac sounds and textures, a single level played briefly.

**Complete set (14 December 2026).** The 59 HD levels convert and read back without error; 10 trials in game
without a crash; integrated into the packs (`r3pack.py --jeu=hd`, `packs.md`). What remains: the texts, the character shadows and
the achievements.

**Measurements 3 and following (14 December 2026)**: `hd_niveaux.md`. AI: 92 % of the behaviors identical, most
of the alterations serve the achievements and the controller; collision and geometry change clearly only in 5 levels (fact_22,
snipe_00, intro_10, intro_15, menumap), with no clear visible difference at the places tried. Small gain: experimental
option, no investment for now; the HD achievements may inspire achievements for the port.

**Provisional conclusion.** On the AI side, the extra cost is small (adjusting one identifier, 4 entries to write from
`Default.xex`). On the loader side, about ten types with an HD variant, plus the DDS textures. The remaining risk is
in the rebuilt content (collision, modified levels) and in the HD engine itself (720p rendering, menus):
to be assessed with a first loading of an HD level.

**Possible next steps, if the decision is made to go for a complete HD set** (otherwise the prototype remains a study tool):
1. menu fonts and texts (second set of fonts, 207 handles);
2. edge lists recomputed at loading, to bring back the original character shadows;
3. procedures 97, 877, 878 and function 451 written from `Default.xex` (probably achievements and statistics);
4. HD textures (DDS/`.btf`) in their native place, then HD sounds;
5. all the levels passed through `hd_to_mac.py` and `walk.py`, then test playthroughs.

### 4.6 Beyond all the versions (new ideas)

None of this exists on PC, Mac, Xbox or HD. Each idea builds on what the study established
(`shaders_hd.md`, GLI code). The PC/Mac version of the port already has a photo mode: it is not repeated here.

| Idea | Benefit | Basis | Cost |
|---|---|---|---|
| Baked lighting in floating-point precision | all versions reduce the RLI (16 bits per component) to 8 bits per vertex before the × 2: banding in dark gradients; keep floating point up to the shader | ISI conversion (`isi.c`), uber-shader | M |
| Grading adjustable live | TSL adjustment and curves done in the shader: setting per level in game, saved to a `.spc` of our own, Mac / Xbox toggle without reloading | `shaders_hd.md` §6, Xbox grading already written (§4.3) | S–M |
| Data-driven bloom | emissive mask = `.spc` list + additive layers (`_ad`, layers `A`/`AVT`); multi-level blur chain instead of the 2003 cross blur; also covers the levels without a list | `.spc` list, layer naming | M |
| Per-pixel fog | same linear formula, without the "jump" of large polygons (floors, sky) caused by the per-vertex computation | `shaders_hd.md` §2.3, `r3_fixed.*` | S |
| True point lights on the characters | the engine reduces each point light to one directional light per object (`GLI_vSendObjectToLights`); per-pixel lighting with range and attenuation | `gli_v11.c`, uber-shader | M–L |
| High frame rate by interpolation | logic kept at 60 fps; rendering interpolates object matrices and camera between two states (120/144 Hz); safer than speeding up the logic (§3 `FrameRate`) | capture of the matrices at the GLI level | L |
| Adjustable field of view | beyond Hor+: ultra-wide, comfort | projection matrix | S |
| "Mirror mode" | entry of the debug menu of the HD executable; if it is a world flipped left to right, a ready-made game mode | meaning to be checked (may be the display of mirrors) | S, to be checked |
| Sharper reflections | planar mirrors at native resolution, blur increasing with distance instead of the fixed Xbox blur | 2003 `Mirrors`, Mac mirrors (`hie.c`) | M |
| Reverb per sector | reverb per zone (caves, interiors) from the sound sectors | sectors (`sct`) | L |

Proposed priorities: per-pixel fog (S, visible right away); floating-point precision and adjustable grading
(following on from the Xbox grading); data-driven bloom (the 2003 glow, improved).

## 5. Foundations to lay now (small, without changing anything in the image)

1. **Sections of the `.ini`**: `[Ameliorations]`, `[Remaster]` (with `Dir`), `[Restaure]`, read by
   `win32_config.c`; `All=max` for tier 1 like OMK, never any effect on the remaster; a key to
   switch between faithful and remaster in game.
2. **Render pass chain** (abstraction, no Vulkan call outside the backend): scene in a color image +
   depth that can be **sampled**, then 0 to n full-screen passes before presentation. With no option active:
   zero passes, identical image.
3. **Texture hook** in the `.cnt` path (§4.1), without effect as long as `Dir` is empty.
4. **Import tool** outside the game, cache in the user's folder.
5. **Faithful/improved captures**, automated (`r3_png.c`, level loaded through `R3_LEVEL`), for each option.

## 6. Proposed order

| Step | Content | Status | Why at this rank |
|---|---|---|---|
| A | §5.1, §5.3 + anisotropic, `SkipLogos`, `UIFilter` | to do | minimal costs, put the hooks in place |
| B | Import of the Better Rayman 3 HD pack + loading screens | **done** for the textures (`r3pack.py`); screens copied into the pack but not read yet | largest visual gain for the least code |
| C | MSAA + alpha-to-coverage, `RenderScale` | to do | general image quality |
| D | Complete SDL3 controller (axes, dead zone, vibration, prompts) | to do | comfort, expected by players |
| E | **Restored, first part**: Xbox grading | **done** | no render pass, data already there |
| F | Per-pixel fog; baked lighting in floating point; grading adjustable live (§4.6) | to do | extend the uber-shader and the grading |
| G | Pass chain (§5.2), then SMAA, gamma/color, soft particles | effect passes **done** (`r3_fx.c`); the rest to do | once the chain is in place, each effect is short |
| H | Glow (`.spc` list, then data-driven bloom), blurred mirrors, drops on the lens | **done**, except the data-driven bloom | require the pass chain |
| I | HD videos, HD sounds | videos **done** (`films/` in the pack, `FilmsDir`); sounds to do | import tools already described |
| J | Cascaded shadows; true point lights; sharper reflections | to do | the heaviest |
| K | Studies: frame rate by interpolation, distant interpolation, draw distance, anchored HUD, field of view, "Mirror mode" | to be studied | require reading the engine |
| L | Complete HD level set (§4.5, continued); HD content (§4.4); reverb per sector | optional | prototype done; decision to be made on the gain |

## 7. Open questions

- ~~Direction of the Mac mipmaps~~: complete chain down to 1 × 1, the same on PC (checked on 2026-12-14).
- ~~Were the HD textures redone?~~ Answer (`xbox_2003.md` §3): all sources have the same drawing.
  The HD version started from the Xbox textures (same DXT1/DXT5 choices) and enlarged them; the Better Rayman 3 HD pack is
  closer to the HD version than to the Xbox, so probably derived from the HD version. Proposed priority order for the
  remaster: Better Rayman 3 HD pack (without DXT) → HD → Xbox ×2 → PC/Mac.
- The Better Rayman 3 HD pack targeted the 2003 PC data: check that it covers the textures of the Mac levels
  (rebinarized in December 2003) and the 1,052 additional Mac entries.
- Do the sizes in pixels of the 2D bitmaps and the fonts depend on the size of the loaded image?
- Xbox grading: correct or not compared with a capture of the real Xbox (purplish snow with the adjustment alone)?
- ~~Exact role of the two `[Glow]` reals~~: read in `Default.xbe` (`xbox_rendu.md` §3). Full-screen effects: the
  script types are listed, the second effect remains to be read (`xbox_rendu.md` §4.3 and §7).
- "Mirror mode" of the HD debug menu: flipped world or display of the mirrors?
- Complete HD level set: does the gain (richer geometry and collision in a few levels, fixes from
  2012) justify the loader and the AI functions to be written?
