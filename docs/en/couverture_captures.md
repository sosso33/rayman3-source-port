# Functions without an in-game capture: why, and how to reach them

*[Version française](../couverture_captures.md)*

Analysis of 2026-12-08 (`tools/uncaptured.py`, `tools/ai_usage.py`). At the time of the analysis: **3,154 original
copies recompiled, 1,906 captured in game at least once, 1,248 never captured**. For each function without a capture,
we look for the paths by which the game can call it.

## Method

- **Call graph** of the Mac fragment (direct `bl` calls), from the roots of the program: all the pointers to code
  stored in the data (entry point, driver tables, callbacks…), **except** the AI tables.
- **AI tables** (procedures, functions, conditions, meta-actions, keywords: 1,893 entries,
  `build/ai_idmap.json`): a function of these tables is called only if a behavior tree of a level uses its
  identifier.
- **Usage in the data** (`tools/ai_usage.py`): the behavior trees are located in the `.lvl` files (8-byte nodes,
  consistent depths, end of tree `00000000 0000 00 08`) and their identifiers counted level by level
  (`build/ai_usage.json`). **Reliability verified**: out of 231 AI functions captured in game, 228 are found in the
  data (the other 3 are meta-actions, stored differently).
- **Mac and PC identical**: the same search on the PC data (build of February 2003, little-endian) gives exactly the
  same 647 identifiers, level by level.

## Summary

| Category | Functions | What it means | Capturable? |
|---|---|---|---|
| AI absent from the data | 402 | called only by AI functions that **no** level uses (neither Mac nor PC) | **no**: dead code in this game |
| Engine | 616 | called by the engine itself (menus, loading, display, input, effects…) | yes, depending on the actions (below) |
| Common AI | 146 | AI functions used by `fix.lvl` (Rayman, menus, camera: the whole game), but in rare situations | yes, situations to be provoked |
| Level AI | 84 | used only in certain levels: 57 in many levels (rare situations), **27 in 1 to 3 levels** | yes, by playing these levels |

The 402 functions "absent from the data" remain original code (procedures of the PS2 or GameCube version, network
links, camera by the AI, texts, memory card…). The reference code keeps them, verified at the random bench and
reviewed; no capture will be able to verify them on real state.

## The 27 functions specific to 1 to 3 levels

| Level | Functions |
|---|---|
| `crush` | `fn_p_stCreateTextWithFormat` |
| `fact_40` | `ANI_fn_vFreeze`, `ANI_fn_vUnFreeze`, `fn_p_stFreezeAnim` |
| `knaar_70` | `fn_p_stSortArray` |
| `lept_15` | `fn_p_stSetCheapCharacterRefObj` |
| `menumap` | automatic demo: `DEMO_fn_vAskToLoadDemo`, `DEMO_fn_vPrepareForRead`, `DEMO_fn_vSetMapToLoadWhenDemoFinished`, `DEMO_fn_vSetTestInputDuringDemo`, `GAM_fn_vGetRandomMapAndDemoName`, `fn_p_stPlayAutoDemo` |
| `moor_00`, `moor_60`, `wood_10` | `fn_p_stHierarchySon` |
| `mount_4x`, `staff` | `fn_p_stBatchSynchroPersoWithPerso` |
| `sea_10` | `fn_p_st_SinusEffect_GetPosition` |
| `staff`, `tower_30` | `fn_p_stComputeXor` |
| `swamp_50` | `fn_p_stPortalActivationProcedure` |
| `swamp_81`, `wood_11` (and `fact_40`) | `ANI_fn_vFreeze`, `ANI_fn_vUnFreeze`, `fn_p_stFreezeAnim` |
| `ten_map` | `fn_p_stChangeTextDefaultColor`, `fn_p_stCreateTextWithFormat`, `fn_p_stFunctTurnToPosition` |
| `tower_40` | `fn_lAddColor`, `fn_p_stCode4VecteurPointAxe`, `fn_p_stColorFunction`, `fn_p_stComparisonOfObjectsCondition`, `fn_p_stFogProcedure`, `fn_vConvertParamToColor` |
| `wood_10`, `wood_19` | `GAM_fn_bIsCharacterActive`, `fn_p_stIsPersoActive` |

Greedy coverage of the 84 "level" functions: `moor_60` (56), then `menumap` (6), `tower_40` (6), `swamp_81` (4),
`ten_map` (3), `wood_19` (2), `staff` (2), `sk8_00`, `lept_15`, `knaar_70`, `swamp_50`, `sea_10` (1 each). But the 57
widespread functions execute only in precise situations: playing the level is not necessarily enough.

## The 616 engine functions, by theme (from their name)

| Theme | No. | In-game action that should call them |
|---|---|---|
| initialization, end, release | 100 | change level, quit the game (the capture must stay armed until the exit) |
| particles and effects (AGO, water, shadows, fog) | 67 | levels with rain, leaves, fire, water, lightning, bubbles |
| display | 63 | varied; much of the GLI drawing goes through Direct3D |
| animation and geometry | 55 | morphing, deformed objects, varied levels |
| 2D menu and options | 51 | option pages, key redefinition, photo (screenshot), bonus, recap |
| saving and loading | 40 | save, load, delete a save; screenshots (BMP, JPG) |
| input | 31 | **mouse**, **force feedback gamepad**, reconnect a gamepad |
| sound | 30 | microphones (positioned sounds) |
| collision and mechanics | 26 | climbing, hanging, platforms, particular obstacles |
| errors and debugging | 10 | error paths (file missing, CD missing): rarely reached |
| multiplayer and screens | 9 | split screen (if the game offers it in a bonus mode) |
| camera | 8 | particular camera cinematics |
| demo | 5 | let the automatic demo run |
| video | 1 | loss of focus during a video |
| others | 120 | to be examined case by case |

## For the next capture

1. Target only the 846 capturable functions (engine, common AI, level AI), not the 402 dead ones.
2. In the game:
   - let the **automatic demo** run on the title screen;
   - go through **all the menu pages**: options, volumes, key redefinition, saving, loading, deletion, photo,
     bonus;
   - use the **mouse** and a **force feedback gamepad** if possible;
   - play **moor_60, tower_40, swamp_81, ten_map, wood_19**, then `staff`, `lept_15`, `knaar_70`, `swamp_50`,
     `sea_10`, `sk8_00`, `crush`;
   - provoke rare situations: varied deaths, climbing, hanging, falls, particular enemies;
   - **quit the game** through the menu at the end, with the capture armed (release functions).
3. The "dead keyboard" of windowed mode comes back after ~700 snapshots: restart, targeting the remaining functions.

The complete lists, function by function: `build/uncaptured.json` (category, levels).

## By AI identifier (and not by function)

A single C function often handles dozens of AI procedures or functions (a big `switch` on the identifier). The capture
keeps only 2 snapshots of it per function (`RPPC_SNAPSHOT_MAX=2`): a function can therefore be "captured" without most
of its cases having been executed. By reading the identifier of the current node in each snapshot of a function of the
tables (`build/ai_ids_seen.json`): **out of 647 identifiers used by the levels, 253 were seen executed, 394 never**
(222 procedures, 110 functions, 46 conditions, 16 keywords).

First world where each of these 394 identifiers appears in the behavior trees:

| First world | Identifiers | Levels that use the most of them |
|---|---|---|
| 1 | 182 | intro_15, intro_20, intro_17, sk8_00, menu_00 |
| 2 | 60 | wood_10, wood_19, wood_11 |
| 3 | 15 | swamp_83, swamp_81, swamp_60 |
| 4 | 10 | moor_60, moor_19 |
| 5 | 13 | knaar_60, knaar_20, knaar_45 |
| 7 | 13 | mount_4x, sea_10, mount_50 |
| 8 | 1 | fact_34, fact_55, fact_50 |
| 9 | 18 | tower_40, lept_15, tower_30 |
| whole game (`fix.lvl` only) | 60 | — |
| bonus and menus only | 22 | ten_map, ship_map, crush, commando |

Conclusion: the main limit comes from the capture (2 snapshots per function), not from the progress: even world 1,
already played, keeps 182 identifiers never seen. A capture that takes a snapshot at each **new identifier** of the AI
functions would see many more of them from the first levels on. Only then would saves generated in worlds 3, 4, 5, 7
and 9 (levels above: `swamp_83`, `moor_60`, `knaar_60`, `mount_4x`, `tower_40`, `lept_15`) cover the identifiers
specific to the later part of the game.

## Recorded demos: dead code in the shipped version (2026-12-09)

The engine's demo system (`src/demo/`, `fn_vDemoReadCompressedTransform`, `DEMO_fn_vGetACompleteCharacterPosition`,
`DEMO_fn_bUpdateDynamicHierarchy`…) replays recorded inputs and positions, read from `Demos\<niveau>\`
(`DEMO_fn_vLoadFromFile`). This folder exists neither in the Mac installation nor in the PC one. The only trigger is AI
procedure 538 (`fn_p_stPlayAutoDemo`, used by `menumap` only): it draws a demo from the list in the engine structure
(`ucNumberOfDemos`) and does nothing if the list is empty. What plays on the title screen left idle is a **video**, not
an engine demo: capture v8 (idle title screen) triggered no demo function. These functions (about twenty) can be
verified only at the random bench.
