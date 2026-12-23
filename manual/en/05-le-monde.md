# 5. The world

*[Version française](../05-le-monde.md)*

← [Contents](README.md) · previous: [The AI](04-l-ia.md) · next: [The characters](06-les-personnages.md)

---

## In brief

The world of *Rayman 3* is a **tree of objects**. Each node of this tree, a "superobject", has a parent, children and
siblings, a position relative to its parent and an absolute position. The scenery, the characters, the camera, the
lights are all nodes of this tree.

The level is divided into **sectors**: volumes that know which of their neighbors are visible from them, which are
audible, which lights illuminate them, at what distance the view stops. When Rayman passes from one sector to another,
the engine wakes up the characters or puts them to sleep according to these lists. A sector can contain **mirrors**
(the water that reflects the sky) and **portals**.

**Collisions** are computed against triangles, spheres and boxes, stored in a space-partitioning tree (an "octree").
Each surface carries a material, which says for example whether the camera must ignore it or what footstep sound it
makes.

The **camera** is itself a character driven by the AI. Several scripts compete for it: the standard camera that
follows Rayman, a "director" that imposes it during cutscenes and effects, the aiming modes. The slightest inverted
test in this sharing shows immediately: frozen camera, camera under the ground.

The **dynamics** move each character forward: speed, gravity, friction, obstacles on the ground, on walls, on the
ceiling, climbing, swimming. They are described by a fairly large structure, of which several size variants exist.

This chapter is the one where the 64-bit pass bit hardest: the partial views of the sectors, written with 32-bit
offsets, made whole sections of the scenery disappear in the native build, until they were replaced by the real
structures.

## In detail

### The hierarchy

`HIE_tdstSuperObject` (`src/hie/hie.h`, template layout confirmed by the code's accesses) carries: the type and the
linked object (`ulTypeOfLinkedObject`, `hLinkedObject`), the children (`hFirstElement`, `hLastElement`,
`lNumberOfElements`), the siblings and the parent, the local and global matrices, the engine frame of the last
computation, the **draw mask** (`lDrawModeMask`), flags, the visual and collision bounding volumes, the transparency,
the display priority, the individual lighting (ambient and parallel colors), the number of the overlay window and a
`bIsSPO` flag.

The matrices are `MAT_tdstTransformation`, of 0x54 bytes: a type on 4 bytes, a 4 × 4 matrix and a scale. The template
gave them as 0x50; all the structures that contained one were shifted by 4 until 2026-12-04
(`docs/en/decompilation.md`, "Structures"; `src/gli/gli.h`).

**The draw mask.** `HIE_fn_bModuleIsDrawn` decides whether a module is sent to the display. The original draws a
module in mode A (0x00800000) if bit 0x02000000 is set, and in mode B (0x01000000) if it is not; the C required bit
0x02000000 **and** one of the two modes. Effect: the reflection of a mirror, sent with this bit removed, contained
only the particles, without scenery or sky; and the mode B modules were drawn over their mode A double, hence surfaces
that flickered on the door of Intro_15. Fixed; bench identical to the original on the five functions that perform this
test (`docs/en/portage_natif.md`, "Incomplete water reflection and flickering duplicate surfaces", 0x1cf930, 0x1cdf70, 0x1cf790, 0x1cf630, 0x1ce8f0).

The first two translation errors found on a real state, on 2026-12-04, were also in HIE: two inverted conditions in
`HIE_fn_vSendCharacterToViewport` (dynamic shadow) and `HIE_fn_SendListOfFakeInstanceToViewport`
(`docs/en/decompilation.md`, "Status").

### The sectors

`SECT_tdstSector` (`src/sect/sect.h`) is a textbook case of the differences between the Mac port's template and the
code. The template counts each **anchored list** (static lights, interacting sectors, sound events) as a single
pointer; yet an anchor (first, last, count) is 12 bytes, and everything that follows the list of characters is shifted
in it. The code places the list of dynamic lights at +0x18 (template: +0x10), the bounds at +0x60 and +0x6c (template:
+0x30), and reads the current and wanted activity as **signed**, where the template says they are unsigned.

The sector carries, according to the sources read: the list of its characters, its static and dynamic lights, its
**graphic** (visible) neighbors and its neighbors in **sound** or **activity** interaction, its bounds, its far plane
(`xZFar`), its camera type, and transition sound events (value and music, as an identifier/address union;
`docs/en/portage_natif.md`, evsons batch).

**What the partial views cost in the native build** (`docs/en/portage_natif.md`, "First games played"):

* the view `AI_tdstSector` described as unknown bytes some anchors that contain pointers. In the native build, it read
  the number of graphic neighbors in the anchor of the static lights: 0 neighbors in Intro_10 instead of 2 to 6. The
  search for the nearest perso looked only at the current sector, and Murfy could not catch most of the red lums,
  stored in a neighboring sector;
* `fn_xGetSectorZFar` and `fn_cGetSectorCameraType` read the far plane in the low half of a pointer: about −0.03
  instead of 0. Clipping then eliminated any box entirely in front of the camera: **0 neighboring sectors visible out
  of 4,522, against 3,657 out of 4,533 after the fix**. The scenery and the lights of the neighboring sectors appeared
  only at the last moment.

Both views now follow the native offsets of `SECT_tdstSector`, with a static assertion; the other partial views of the
sector were verified (col, gam_viewport, sct, think, ai_fn1). The PowerPC assembly is unchanged.

**The sector change.** `fn_vInitObjectsWhenPlayerChangeSector` reinitializes the sectors that are **not** in the
activity list of the new sector; an inverted condition did the opposite, found by a trace of the writes on a real
state (`docs/en/decompilation.md`, 2026-12-08).

### Displaying the sectors, mirrors and portals

`src/sct/sct_mirror.c` sends the current sector to the display window with its **mirrors** (reflection through a
symmetric camera) and its **camera portals** (view from another camera, possibly rendered into a texture).
`SCT_fn_vSendSectorWhereIAmToViewportWithMirror` was verified on constructed cases at wave 9
(`docs/en/decompilation.md`).

The water of Intro_15 is a mirror. A helper of `GLI_vAdjustCameraToMirror` (0x173e90) tested whether the projected box
of the mirror is visible with an expression that was always false; the original returns true when the box is not empty.
The reflection and the surface of the water were cut: black water. Fixed (`GLI_fn_bProjectedBoxIsVisible`): the water
reflects the sky (`docs/en/portage_natif.md`, "Black water around the plateaus of Intro_15"). The state of this water was
documented with a reservation: reflection limited to the marked objects, "to be confirmed on the original" (`git log`,
commit `f6cff74`).

The 2003 Xbox version follows the same principle (symmetric camera, sector redrawn, depth cleared, then normal scene),
but draws the reflection separately and copies it back slightly blurred (`docs/en/xbox_rendu.md` §5). The port offers it
as an option (`XboxMirrorBlur`, 0 by default), through native hooks in `src/sct/sct_mirror.c` (chapter 8).

### Collisions

`src/col/col.h` describes the elements according to the code's accesses: indexed triangles (type 1: material, face
normals, box index), spheres (type 7) and aligned boxes (type 8). The collision object follows the template, confirmed
by the code.

* **The octree**: each leaf carries a compact list of faces (count, then indices of one or two bytes), and a table
  gives the base of the elements. Their lengths were missing from the loader's schema; the bytes were swapped by
  4-byte words on the Mac data, hence a read and a write outside `COL_g_d_lOctreeFaceStamp` (chapter 3).
* **The static obstacle table** is used by the camera (`CAM_g_d_stCollisionObstacles`) and by static collision: 75
  elements at most, end compared with element 76. Defined in the native build with a single element (size unknown to
  the registry of globals), it overflowed onto the octree's face buffer (`docs/en/portage_natif.md`,
  "Crash in the camera collision, continued"). `COL_fn_vAddInStaticCollisionTable` itself had an inverted
  condition, first taken for a bug of the original then fixed (`docs/en/decompilation.md`, wave 6).
* **The absent material** is 0xFFFFFFFF in the data. In the native build, the non-relocated word is extended with
  zeros; comparing it with `(pointeur)-1`, which is 0xFFFFFFFFFFFFFFFF in 64 bits, made the camera dereference
  0xFFFFFFFF. The comparison goes through `GMT_C_InvalidCollideMaterial` (same document).
* **The zones** of an engine object are stored in its collision set: ZDD, ZDE, ZDM, ZDR lists and activation lists
  (`src/cs/cs_types.h`). Rayman's fist marks its ZDM zone "privileged deactivated" on its return; the original clears
  it at the next throw by copying the model again (chapter 6).
* **The AI's ray cast** (`fn_vComputeCollideResult`, `src/col/col_ray_v7.c`) looks for the first object touched by a
  segment, in the scenery and among the characters.

A bug of the **PC data** affects collision: the element of `tower_30` whose edge list is too short makes the PC game
read reals as edge indices, in `COL_fn_vCollideStaticSphereWithFaceEdge`. The port does the same: these reads stay
within the zone of the level, so no crash is expected, but their effect on collisions has not been tried in game
(`docs/en/bugs_originaux.md`, "Game data").

**The collision of the HD version** is not "redone everywhere", as was first believed: it is the octree, an
acceleration structure, that is recomputed. The collision geometry changes markedly only in a few levels (mostly
fact_22, snipe_00, intro_15, intro_10 and menumap), without a clear visible difference at the places tried
(`docs/en/hd_niveaux.md` §2 and §3).

### The camera

The CAM module (`src/cam/`) carries the camera kinematics information, the transparency of the objects that mask the
view, the update of the cameras and their constants; the "shooter" camera has its structure in
`src/ai_interp/cam_shooter.h`, and its modes are called at each engine frame by AI procedures: locked lateral aiming
(`fn_StrafeLockMode`), back (`fn_BackMode`), Mario (`fn_MarioMode`) (`src/cam/cam_shooter_modes.c`).

The camera is a perso (the engine object has a non-null `h_Cineinfo` block for a camera, `src/gam/gam_object.h`).
Several behaviors share it; the native traces (`R3_TRACE_CAM`) made them visible (`docs/en/portage_natif.md`,
"Camera frozen sideways after the Intro_15 cinematic, black triangle at the bottom of the screen during the tutorial"):

* the standard camera, `StdCam`, follows Rayman in behaviors such as `CHR_Mario` and `ODA_Mario`;
* `ODA_Director` imposes the camera during cutscenes and effects (`SetForce 620/621`, flag 0x2000);
* according to the rppc snapshots, the original's camera switches to `ODA_Mario` when Rayman passes from his
  initialization state to his waiting state; the look key switches it to `ODA_Look`.

The player could not turn it with the right stick on Mac, although its scripts read these axes: the port supplies them
(chapter 4).

It is condition 86, inverted, that let the director impose the camera endlessly (chapter 4). Other CAM errors were
found on captures (`CAM_fn_vConstraintMoveCutAngles`, `CAM_lHaveITakeSThgIntoTheMug`, `docs/en/decompilation.md`,
2026-12-04); the camera was the first victim of the absent material in 64 bits (above).

The camera of the **title screen** stayed frozen in the cave, then its trajectory sank: graph functions were missing,
a partial view of the list of cutscenes gave "cutscene in progress" as always true in the native build, and
`fn_p_st3DProc` had an inverted condition (chapter 4). The orientation of the camera and the Direct3D → Vulkan
conventions were verified on this occasion: no flip (`docs/en/portage_natif.md`).

On PS Vita, the camera of the fix was destroyed at the level change, because of an array size that the compiler took
literally (chapter 6).

Bugs of the original noted in the camera (`docs/en/bugs_originaux.md` §1): `CAM_memcpy` (0x8c730) advances by 4 bytes to
copy each remaining byte; `CAM_fn_vSendParametersToParsing` (0x8aa10) corrects the linear acceleration when it is the
angular one that is zero; `CAM_fn_vComputeSpeed` (0x7b470) tests a bit outside a byte, always false;
`CAM_fnx_ComputePosPound` (0x8e1b0) wraps one angle and not the other.

### Dynamics and mechanics

`DNM_stDynamics` is in `src/dnm/dnm_types.h`; the mechanics (speeds, limits, sorting of the obstacles) in `src/mec/`.
The `.dbg` of the HD version gives the size of blocks without a C header: `eST_BaseDynamics` 332 bytes,
`eST_AdvancedDynamics` 468, `eST_ComplexDynamics` 808, `eST_Report` 364 (`docs/en/format_dbg_hd.md` §6). These sizes are
those of the HD zone.

The large mechanics functions (`MEC_p_stDynamicsBaseMechanics`, `MEC_fn_vGroundObstacleManagement`, climbing, "Gi"
ceiling, swimming, base collision) were written at waves 7, 8 and 12, verified on constructed cases then by graft; the
grafts corrected several inverted conditions before delivery (`docs/en/decompilation.md`). `MEC_fn_bCollision` discarded
every ordinary obstacle before being fixed (wave 8).

**The glide.** In helicopter mode, Rayman imposes vz = −4 + (vz + 4) · 0.95ⁿ (`fix.lvl`, gravity 0), which must
converge toward −4 m/s. In the native build, a read of the speed at the 32-bit offset made it fall back to −0.20 m/s
at 60 frames per second, and rise when moving toward +X; fixed, measured at −4.0 m/s (`docs/en/portage_natif.md`,
"Glide").

**The sizes in the native build.** The dynamics were allocated at the 32-bit sizes; the bounds are taken from the
native layout (`blocks.c`, `dnm.c`, same document).

**Bug of the original**: `MEC_fn_vDynamicComputeAbsoluteMatrix` reads uninitialized memory (`MAT_fn_vCompose`); it is
one of the bench's three known failures (chapter 12).

### Waypoints, graphs, links

The waypoints, graphs and arcs are in `src/wp/wp_types.h`, templates confirmed by the code. The shortest path of the
graphs (`WPG_fn_lShortestPath`, used by the hoodlums) allocated its arrays of pointers at 4 bytes per node: in the
native build they overflowed onto the neighboring blocks of the heap and corrupted a morphed object (crash when the
hoodlums wake up in Wood_11). Sizes as `sizeof`; verified under AddressSanitizer, 7,000 engine frames
(`docs/en/portage_natif.md`, "Crash in the morphing of Globox").

The LNK module carries the AI procedures and functions for the **links** between characters (platforms, linked
actors): each one finds the linked actor of the perso targeted by the ultra-operator (`src/lnk/lnk.c`).

## Where it lives

| | |
|---|---|
| the hierarchy | `src/hie/` (`hie.h`, `hie.c`, `send_module_v7.c`, `hie_dyn_v7.c`, `cheap_v7.c`) |
| the sectors | `src/sect/` (structure, transitions), `src/sct/` (display, mirrors, sector change) |
| collisions | `src/col/`, `src/cs/cs_types.h`, `src/gmt/` (materials), `src/zdx/` |
| the camera | `src/cam/`, `src/ai_interp/cam_shooter.h`, `src/ai_interp/cam_cine.c` |
| dynamics and mechanics | `src/dnm/`, `src/mec/`, `src/sol/` |
| waypoints and links | `src/wp/`, `src/lnk/` |
| the native traces | `port/glue/r3_camtrace.c` (`R3_TRACE_CAM`, `R3_TRACE_POS`), `port/glue/r3_teleport.c` (`R3_TELEPORT`), `port/glue/d3d8.c` (`R3_PROBE_MIRROR`) |
| the findings | `docs/en/portage_natif.md` ("First games played"), `docs/en/bugs_originaux.md`, `docs/en/decompilation.md` ("Structures") |

## What is not established

* **The water of Intro_15**: the reflection limited to the marked objects is "to be confirmed on the original". Fine
  streaks remain where the data have almost coplanar faces (chapter 8).
* **Several names of engine and mechanics flags** are "assumed" (`src/gam/gam_engine_loop.c`: flag of the sector
  change test, mechanics bit, camera follow mode).
* **The remaining partial views**: 25 headers with partial views with padding "to be reviewed", and several views of
  the same sector structure still coexist (`SECT_tdstSector` against `GAM_tdstSectorView`, `AI_tdstSector`,
  `RAY_tdstSector`…) (`docs/en/portage_natif.md`, "Wave 20"; `docs/en/decompilation.md`, "Structures").
* **Rare collisions and mechanics** have never been captured in game (`docs/en/plan_capture.md`, step M16, "assumed");
  they are verified only on the bench and by graft.
* **The real game beyond the first levels** (enemies, mechanisms) is not covered by the native build: as of
  2026-12-13, the bosses, the bonus levels and the worlds after Wood_11 have not been tried
  (`docs/en/portage_natif.md`, "Risks for the rest of the game" and "Games played").
