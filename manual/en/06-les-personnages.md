# 6. The characters

*[Version française](../06-les-personnages.md)*

← [Contents](README.md) · previous: [The world](05-le-monde.md) · next: [2D menus, cutscenes and videos](07-menus-cinematiques-videos.md)

---

## In brief

In the engine, a "character" (a *perso*) is much broader than the creatures of the game: Rayman, Globox, an enemy, but
also the camera, an object generator, an invisible trigger or a thrown fist are persos. Each one is an **engine
object** made of optional blocks: one block for appearance and animation, one for its identity in the game, one for
its dynamics, a "brain" for its AI, one for the camera, one for collision, one for the path, one for the light, one
for the sector, one for the microphone, one for the sound.

A perso has **states**; each state plays an **animation** and leads to other states through transitions. The
animations carry **events** at precise frames: play a sound, launch a particle, notify the AI.

Some objects are born during the game: Rayman's fists, projectiles, shards. These are the **"always"** objects,
created in reserved slots from a model, then given back when they are finished.

The visible **effects** (smoke of the fists, sparks, aiming targets, score counter, "+10", life gauges, water, fire,
grass) are produced by a family of modules called AGO, with classes and method tables.

It is in these objects that the 64-bit pass did the most discreet damage: block copies written with their 32-bit size
hard-coded, half-empty method tables, indices that went outside their array. Each one showed up in game through a
precise symptom, and was fixed without changing the PowerPC assembly.

## In detail

### The engine object and its eleven blocks

`tdstEngineObject` (`src/gam/gam_object.h`):

| offset | block | role |
|---|---|---|
| +0x00 | `h_3dData` | 3D data: states, families, object tables, channels, animations |
| +0x04 | `h_StandardGame` | standard game: family, model, personal type, superobject |
| +0x08 | `h_Dynam` | dynamics |
| +0x0c | `h_Brain` | brain (mind and AI, chapter 4) |
| +0x10 | `h_Cineinfo` | non-null for a camera |
| +0x14 | `h_CollSet` | collision set and zones |
| +0x18 | `h_MSWay` | path |
| +0x1c | `h_MSLight` | light |
| +0x20 | `h_SectInfo` | sector |
| +0x24 | `h_Micro` | microphone (listener of the sound) |
| +0x28 | `h_MSSound` | sound (attenuation specific to the object, chapter 9) |

The standard game block (`tdstStandardGame`) carries the family type (−1: invalid perso, "assumed"), the model type,
the personal type (from 0x10000 on: "always" object, index plus 0x10000) and the superobject of the hierarchy.

The 3D block (`tdst3dData`) carries the initial state and the current state, the first state of the current action,
the initial and current object tables, the family, the matrix of the object, the current frame of the animation, a
repeat flag, the next event of the animation and the counter of each event (0: to be played, 0xFF: never).

### States, transitions, animations

The PLA module animates the persos: states, actions, channels (`src/pla/pla.h`). The families, states, channels,
animations and secondary animations are described in `src/gam/gam_object.h`.

* **The transitions.** `tdstTransition` was 13 bytes in the headers, 12 of them unknown, which carry 231 pointers in
  the fix. Wave 17 named them: sibling, target state, state to reach (`docs/en/portage_natif.md`, wave 17).
* **The animation banks.** There is no `ani%d` bank on either Mac or PC: the families are in bank 0 (fix), 1 and 2
  (level). The bank slots are 20 bytes with a pointer at +8; the family bank zones begin with 44 skipped bytes (same
  document, wave 18 and listing of `PLD_fn_vLoadLevel`).
* **The computation of the frames.** The 3D animation (`fn_vComputeGeometricJobs`, `fn_vComputeDeformation`,
  `fn_vComputeNewVerticesForNode`) was written at wave 9 and verified on constructed cases; the interpolation of the
  animations at wave 6 (`docs/en/decompilation.md`). On PC as on Mac, character deformation and morphing are done by the
  processor (`docs/en/shaders_hd.md` §3.2). It is a significant share of the time on PS Vita: moving the points by the
  bones cost 1.67 ms per frame there, then 1.04 ms once the fused multiply-add was computed inline
  (`docs/en/portage_natif.md`, "render thread", tests 14 and 15).
* **The animation events.** `src/pla/pla_events.c` manages the counters of the events when a state or a secondary
  animation starts, and plays the "exit" events at the state change. `fn_vPlayEvent` (0x195320) sends the sounds: the
  original sends type 0 to the sound object type that the game calls "Voice" and type 2 to the one it calls "Sound",
  **crossed names** (the "Voice" global carries the sound effects). The C had inverted them: the loop of Murfy's wings
  arrived on the voice type, the condition "is a voice playing?" stayed true, and the camera stayed frozen on Murfy in
  Intro_15. The proof comes from the rppc snapshots; the random bench did not see the difference
  (`docs/en/portage_natif.md`, "Opening cinematic of Intro_15 silent, then camera frozen on Murfy").
* **Freezing.** The ANI module freezes and unfreezes the animations of an actor; only three levels use it
  (`docs/en/couverture_captures.md`, "The 27 functions specific to 1 to 3 levels").
* **Morphing.** The MOR module, and AI procedures (`fn_p_stPrepareMorphMT`, chapter 4). The compatibility checks of
  `MOR_fn_xMorphing` compared halves of pointers in the native build as long as the view `MOR_tdstGeometricObject_`
  was not replaced by `GEO_tdstGeometricObject` (`docs/en/portage_natif.md`).

### Lip synchronization

The last phoneme of the current voice is stored in `SND_g_cLastMarker`; `fn_vPlayNewLipsSynchro`
(`src/ai_engine/lips_v7.c`) reads it to synchronize the lips, and the "lips" sound procedure resets it to 42 (none)
before each line (`docs/en/son_usnd.md`, "Markers"). The lip channel carries a sound object, which the glue truncated
to 32 bits: crash at the first cutscene voice, fixed (`docs/en/portage_natif.md`). With the silent sound backend, the
lips do not move.

### The "always active" persos and the "always" objects

Two neighboring notions, both in `src/ai_engine/always.c`:

* the **always active** persos: a list of the engine structure, which keeps certain persos active whatever the sector.
  In Knaar_70, the loaded list has 15 persos (Rayman, camera, Globox, generators…) (`docs/en/portage_natif.md`,
  "Risks for the rest of the game");
* the **"always"** objects, created during the game in the slots of `GAM_g_stAlways` (`tdstAlways`: number of slots,
  models, superobjects of the slots, initial engine objects, generator of each slot; a slot is free when its linked
  object is null).

Two initialization constants were named after their use at wave 10: 4 = death of the player, 5 = "always" object
created (`docs/en/decompilation.md`).

**The copying of the blocks.** When an "always" is created, the engine copies the blocks of the model.
`fn_vCollSetCopyClone` (0x181fc0) copies the collision set over 68 bytes, that is the position of the first pointer in
32 bits; in the native build, these 68 bytes stopped in the middle of the pointers. Rayman's fist marks its ZDM zone
"privileged deactivated" on its return; the original clears it at the next throw by copying the model again, the
native build kept it. Effect: **only the first fist thrown after loading hit the scenery**. The copy uses `offsetof`;
same defect fixed in the copies of the sound, of the standard game and of the 3D data (16, 100 and 436 bytes
hard-coded → `sizeof`). Measured in the gallery of Intro_17: the fists bounce off the stained-glass windows instead of
going up to 18 m beyond (`docs/en/portage_natif.md`, "Rayman's fists going through walls").

**The persos of the fix at a level change.** A perso of the fix is only deinitialized when the level changes; the
others are destroyed. The list that says which ones belong to the fix was declared with a single element in
`src/ai_engine/engine_object.c`. The PS Vita compiler (GCC) deduced from this that it was enough to look at the first:
the camera, at the next rank, was destroyed, then reinitialized without dynamics. Clang, on Mac, does not make this
deduction. Fixed by the real size (20) in the native build, and by a compilation option for the other arrays of the
same kind (`docs/en/portage_natif.md`, "The game on Vita", 2026-12-13).

Other differences at the end of Intro_10 come from the same mechanism (same document): `fn_vSectInfoCopyClone` (empty
in the original, 0x188be0) was missing from the block table; the mind of an "always" was carved out of the memory that
follows the translated mind; the sizes of `fn_ulDynamSizeOf`, `fn_ulBrainSizeOf`, `fn_ulMSWaySizeOf` had to be
written.

### The effects: AGO, AGO2, AGO3

`src/ago/ago.h` groups three modules: AGO (particles, triangles, icons, gauges, 2D images), AGO2 (the block allocator
with handles, `AGO2_MEM`) and AGO3 (effect classes with method tables). There is no template for these structures: the
layouts are deduced from the code's accesses.

* **The particle creators** `CreateType…AGO` and the AGO2 particles were written at waves 5 and 8; `AGO_vAddParticle`
  and `AGO_vProcessPart` at wave 9 (`docs/en/decompilation.md`).
* **The AGO3 classes.** The 29 AGO3 method tables had 73 null slots (Process, Display, DesInit, Kill_Enabled). Without
  Process, the aiming **targets**, recreated at each engine frame by the AI, never died, and the 2,048 places filled
  up. Wave 22 wrote the 73 methods and three GLI drawing functions, verified by graft on a real state (100% coverage
  of the original outside unreachable code). Effects, targets and "+10" are displayed (`docs/en/portage_natif.md`,
  "Effects, targets and score that were not displayed").
* **The score counter.** `AGO3_DigitalScoreDisplay_vDesInit` (0x288f0) was written from the assembly and is **not
  verified on the bench** (global state to be supplied); the score screen at the end of Intro_10 was displayed
  afterwards (same document, "Optimization of the native build"). The digit counter and the end-of-level score
  screen, cages included, were confirmed by playing on 2026-12-13 (same document, "Games played").
* **The smoke of the fists.** The Init functions of `AGO3_FistSmoke` and `AGO3_TurningFistSmoke` take the sprite index
  modulo 64 for 50 sprites per side: **bug of the original**. Sprites 50 to 63 fall outside the object; in the native
  build, booleans landed on the method table of the neighboring block, hence a crash in `AGO3_vBurryDiedParts`. In the
  native build, the indices wrap modulo 50 everywhere. Two classes (`AGO3_HurricaneUpper`, `AGO3_LightExplosion`)
  receive the space of their native structure (same document, "Crash in AGO3_vBurryDiedParts").

There remain, **as in the original** (same section): a raw pointer to the turning smoke, stale after the compaction of
the AGO2 heap; `AGO3_SimpleSparks_vInit`, which keeps `this` during an allocation; and a read outside the array of the
score digits.

Bugs of the original in AGO (`docs/en/bugs_originaux.md` §1): `AGO2_MEM_Alloc` (0x22080) in practice almost always keeps
the first zone that is large enough instead of the best one; `CreateType60AGO` (0x13d70) takes the height of the
starting point as the first shard size; `CreateType1204AGO` (0x11d20) replaces the Z of the particle with an absolute
value drawn between 0 and 0.3.

**Effect types that do nothing on Mac.** The level scripts also launch, through `AGO_vAddParticleContd`, types that
the Mac classifies as "without effect" (5000 to 5013, 7001, 7002…). On the 2003 Xbox, several are screen effects: type
5013 turns the image into desaturated outlines when a cage is freed. PC and Mac add a blue 2D overlay instead
(`docs/en/xbox_rendu.md` §4.3). The port's `XboxScreenFx` option, 0 by default, restores only type 5013 for now
(`docs/en/portage_natif.md`, "Effect passes and Xbox glow"; chapter 8).

### Water, fire, grass

The `src/fx` folder carries C++ methods of the game written in C: `C_WaterFx`, `C_FireFx`, `C_GrassFx`, and the list
`C_FxList` (`docs/en/decompilation.md`, waves 12 and 13). In the native build, the generated method table of `C_FireFx`
had only one null word: reloading a game from a level with fire (Wood_10) called the destructor outside the array. The
tables of `C_FireFx` and `C_BaseFx` and their destructors (0xfc250, 0xfb8a0) are written in the native build
(`docs/en/portage_natif.md`, "Crash when reloading a game from a level with fire").

**The water** is a true small simulation, done by the processor, for every element one of whose textures has `waterfx`
in its name: a height grid where a damped wave propagates, stirred by the passage of the main character and by the
rain. The heights do not move the surface: they shift the reading of its texture, which draws the ripples. The effect,
studied first in the Xbox executable, is common to the two versions (`docs/en/xbox_rendu.md` §4.1).

### Gauges, shadows, "cheap" persos

* `GLI_vDisplayLifeBars`, `GLI_vDisplayBigBossLifeBars` and `DrawToby` were written at wave 12
  (`docs/en/decompilation.md`).
* A character's shadow goes through `shw_fn_vInternalDrawShadow` (wave 9) and, on PC and Mac, through **stencil shadow
  volumes** built by the processor (`docs/en/shaders_hd.md` §3.4; chapter 8).
* The "cheap characters" (`src/hie/cheap_v7.c`, `tdstCheapCharacterList`) and the fake instances
  (`HIE_fn_SendListOfFakeInstanceToViewport`) are used to draw numerous objects without a full perso: the yellow lums
  of Intro_15 are among them (`docs/en/portage_natif.md`, "Yellow lums in the sky of Intro_15").

### What the HD version names

The debug `.lvl` files of the HD version, carried over to the Mac data, name 824 families out of 825, 13,507 states
(all with an identical signature) and 8,002 animations by the path of their `.a3d` file (`docs/en/format_dbg_hd.md`,
"In brief"). The field `aUnknown00c` of `CINE_tdstCineActor_` is in fact the name of the actor (same document §6). The
names of the persos, models and families and those of the textures are already in the Mac data.

## Where it lives

| | |
|---|---|
| the engine object and its blocks | `src/gam/gam_object.h`, `src/ai_engine/engine_object.c`, `src/ai_engine/blocks.c`, `src/ai_engine/collset.c` |
| states, animations, events | `src/pla/`, `src/ani/`, `src/ai_engine/anim.c`, `anim_deform.c`, `channel_v7.c`, `events.c`, `interpol.c` |
| morphing | `src/mor/`, `src/ai_engine/morph.c`, `morph_list_v7.c` |
| "always" and always active | `src/ai_engine/always.c` |
| lips | `src/ai_engine/lips_v7.c` |
| effects | `src/ago/` (AGO, AGO2, AGO3 and their wave 22 methods), `src/fx/` |
| gauges, shadows | `src/gli/lifebars_v12.c`, `src/gli/toby_v12.c`, `src/shw/`, `src/gli/gli_shadowvol_v9.c` |
| the native diagnostics | `port/glue/r3_ago3.c` (null methods), `port/glue/r3_agocheck.c` (`R3_AGO_CHECK`), `port/glue/r3_objdiag.c` (`R3_OBJ_DUMP`, `R3_OBJ_HIDE`) |
| the findings | `docs/en/portage_natif.md` ("First games played", "Games played", "The game on Vita"), `docs/en/bugs_originaux.md`, `docs/en/xbox_rendu.md` |

## What is not established

* **`AGO3_DigitalScoreDisplay_vDesInit` is not verified on the bench.**
* **The other screen effects of the Xbox** (types 2027, 5002, 5007, 5008, 5010 and 5011) are recorded but not
  reproduced by the port; part of their settings remains to be read (`docs/en/xbox_rendu.md` §4.3 and §7).
* **The particles of rare types** have never been captured (`docs/en/plan_capture.md`, step M14, "assumed"); the
  correspondence between particle types and AGO2 functions goes through `AGO_vAddParticleContd`, which was not
  decompiled when the plan was written (same document, "Limits").
* **The block size functions**: several size functions (`fn_ulDynamSizeOf`, `fn_ulBrainSizeOf`, `fn_ulMSWaySizeOf`)
  were listed as not written at wave 20; their current state is not taken up by the following sections of the
  document.
* **The blocks without a C header** (base, advanced, complex dynamics; report; SAI entry) are known only by their size
  in the HD `.dbg` (`docs/en/format_dbg_hd.md` §6).
* **The partial views of AGO3 objects**: four were fixed; it is not established that none remain.
