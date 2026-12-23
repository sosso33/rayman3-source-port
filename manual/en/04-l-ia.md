# 4. The AI

*[Version française](../04-l-ia.md)*

← [Contents](README.md) · previous: [The data](03-les-donnees.md) · next: [The world](05-le-monde.md)

---

## In brief

Almost everything that happens in *Rayman 3* is decided by **scripts**: Rayman, the enemies, Murfy, the camera, the
menus, the cutscene triggers. These scripts are not text. Ubisoft's tools compiled them into **trees** of small nodes,
stored in the level files. The engine contains an **interpreter** that walks these trees at each engine frame and
calls, node by node, a function of the engine.

Each character has an AI **model**. A model has **behaviors**; a behavior is a list of **rules**, each one a tree.
There are two scripts per model: the "intelligence", which follows the current behavior, and the "reflexes", which
react. Each character also has its **design variables**: the values that the designers declared for it (a counter, a
target, a list of positions).

The nodes designate **conditions** ("is this sound playing?"), **functions** that return a value (an angle, a
distance), **procedures** that act (play a sound, change behavior), **operators** ("perso.field", assignment) and
**fields** of the engine (a character's speed, its position). They are stored in tables by number, and each call goes
through a function pointer.

This part of the engine was the hardest to verify. A condition whose test is inverted very often goes unnoticed by a
bench that draws random values, and reveals itself only in game: a dialogue that never starts, a frozen camera,
projectiles never fired, the game closing at the first ledge grab. Several of these decompilation errors were found by
playing the native port, then proven on snapshots of the original.

## In detail

### The node, the tree, the behavior

`src/ai/ai.h` describes the node, `tdstNodeInterpret`, on 8 bytes:

| offset | field | role |
|---|---|---|
| +0x00 | `lParam` / `pParam` | identifier, constant, or reference depending on the type |
| +0x04 | `uwNodeToSkip` | number of nodes until the end of the argument or of the loop, memorized at the first skip (0: not computed yet) |
| +0x06 | `ucDepth` | depth of the node in the tree |
| +0x07 | `ucType` | type of the node: index in `AI_g_a_fnEvalNode` |

A function or a procedure receives the node that **follows** its own: its identifier is the parameter of the previous
node (same file). The types read in the table `AI_g_a_fnEvalNode`:

| `ucType` | name |
|---|---|
| 0 | keyword |
| 1 | condition |
| 2 | operator ("perso.field", "perso.variable"…) |
| 3 | function |
| 4 | procedure |
| 5 | meta-action |
| 8 | end of the tree |
| 9 | engine field |
| 10, 11 | reference to a design variable (same function) |
| 41 | subroutine call ("assumed: last type of the table") |

`docs/en/plan_capture.md` ("Method") gives the size of the tables read back from the fragment's data: 42 node types, 29
operators, 20 fields (each with a read and a write), plus the tables of field types, of design variable types and of
meta-actions. Procedures, functions, conditions, meta-actions and keywords together form 1,893 entries
(`docs/en/couverture_captures.md`, "Method").

The structures around the node (`src/ai/ai.h`):

* `tdstComport`: the trees of the rules, a "schedule" tree (`p_stSchedule`, whose first node is used to start over),
  the number of rules;
* `tdstIntelligence`: the schedule and the current behavior, the previous one, the **action table**, the initial
  behavior;
* `tdstScriptAI`: the behaviors of a script and the default initial behavior;
* `AI_tdstAIModel`: intelligence script, reflex script, design variables, macros (subroutines);
* `AI_tdstMind`: the mind of a character, which points to its model; `tdstBrain`: the block of the engine object that
  carries the mind.

An entry of the action table is 104 bytes: eight parameters (integer, real or vector), the node of the action, and the
number of the rule that launched it.

### The interpreter

`fn_p_stEvalTree` (`src/ai/ai.c`) dispatches the evaluation of a node to the table of types; `fn_p_stEvalCondition`,
`…Operator`, `…Function` and `…Procedure` then fetch the pointer from their table by identifier.
`fn_p_stIntelligenceEvalTreeEngine` (0x74ca0, `src/ai_interp/interp.c`) evaluates the nodes of a tree one after
another until an end: end of tree, stop, behavior change or end of action. It also handles subroutines, the walk
through the arguments, the action table and the behaviors.

The AI **orders** that concern other characters are queued and executed once per engine frame by
`AI_vBatchProccessOrder`, just after the engine loop (chapter 2).

**Values** circulate in `tdstGetSetParam`: a union of values and a type (`AI_C_eGetSetType…`). The types named in
`src/ai/ai.h` go from the integer (6) and the real (8) to the vector (21), the perso (11), the behavior (34), the
sound event (33), the graph (45, "assumed"); several carry the mention "assumed".

### Where the AI code was placed

The first AI module (`src/ai`) was written on 2026-12-04: tables of conditions, functions, procedures, operators, and
the interpreter's dispatch. Wave 3 (2026-12-07, four agents) added about 980 functions to it, one folder each
(`docs/en/decompilation.md`, "Status"):

| folder | content |
|---|---|
| `src/ai_fn1` | conditions, functions, procedures |
| `src/ai_fn2` | procedures, operators, fields |
| `src/ai_interp` | engine of the interpreter, lists, design variables, shooter camera |
| `src/ai_engine` | engine side: collision sets, zones, objects, states, pause, scores, 2D menu, teleportations |

The following waves finished the large pieces (`fn_p_stAffectOperator`, `fn_p_st3DProc`, credits, saving, texts,
aiming), then, in the native build, the functions encountered that had not been written (chapter 2 and below).

### What the data use

`tools/ai_usage.py` locates the behavior trees in the `.lvl` files (8-byte nodes, consistent depths, recognizable end
of tree) and counts their identifiers level by level. Reliability verified: of 231 AI functions captured in game, 228
are found in the data; the other three are meta-actions, stored differently. The same listing on the PC data gives
**exactly the same 647 identifiers**, level by level (`docs/en/couverture_captures.md`, "Method").

Consequence (same document, "Summary"): 402 functions are called only by AI functions that no level uses, neither Mac
nor PC. They are leftovers from other versions (PS2 or GameCube, network links, memory card…): **dead code in this
game**, kept in the reference code, verified on the random bench and reread, but which no capture will be able to
verify. `docs/en/bugs_originaux.md` §4 cites procedures that evaluate their arguments without doing anything in the Mac
version 1.0.2 (language of the PS2 version, cheat 679, AGO 694 to 696, shadow mode 407 to 409, memory card, segment
display 708).

After the native build was brought up, the 149 function pointers left null in the native tables were inventoried:
**all without effect** — functions empty in the original, functions that no level uses, field never called, or end of
a table declared too large (`docs/en/portage_natif.md`, "Risks for the rest of the game").

### The design variables

Each model declares its variables (`tdstDsgVar`, `tdstDsgVarInfo`: offset in memory, type, save type, initialization
type). Each character has three buffers: default values, initial values, current values (`tdstDsgMem`, `src/ai/ai.h`).
An array in a design variable is stored in words of the size of a pointer in the native build (`AI_tdxDsgVarWord`), a
vector occupying three words, but with **its three reals contiguous at the start**: that is how the game reads them
(`fn_ucGetDsgVarVector`), and the loader had first done it differently (chapter 3).

In 64 bits, the sizes change: `fn_ulSizeOfDsgVar` counted 4 bytes per pointer, and the offsets `ulOffsetInDsgMem` are
read from the file. The native loader recomputes them (alignment 8) and rearranges the three buffers
(`docs/en/portage_natif.md`, wave 18). The pointer variables copied on 4 bytes by `AI_fn_vInsertDsgVarValue` (types 13,
15, 20, 22, 23) were truncated (wave 17).

### Pointers in 32-bit words

The inventory of 2026-12-08 counts 226 pointer ↔ integer conversions in `src/`, **90% in the AI**
(`docs/en/portage_natif.md`, "Established"): `tdstNodeInterpret.lParam` and `tdstGetSetParam.uParam.lValue` carry pointers.
Hence, in the native build:

* the node carries a `lParam` / `pParam` union whose 64-bit layout differs from that of the file: translated at load
  time (`src/ai/ai.h`);
* functions that find no perso wrote a "null" on 4 bytes into an 8-byte pointer: the high half of a previous value
  remained. The macro `AI_M_vSetNullRefParam` (null pointer in the native build, same code in 32 bits) was placed in
  18 spots, and the new game stopped crashing (`docs/en/portage_natif.md`, "First games played");
* the sound event reference of the condition "is this sound playing?" (`fn_p_stIsSoundPlaying`, 0x38460) went through
  a 32-bit integer: address truncated, then dereferenced. It now goes through a pointer (same section).

### The decompilation errors revealed by playing

All these fixes are made **for all targets** and verified; they are not bugs of the original. Unless noted, only the
fixed function changes PowerPC assembly (`docs/en/portage_natif.md`, "Wave 20" and "First games played"):

| function | address | what the C did | effect in game | proof |
|---|---|---|---|---|
| `fn_p_stDotOperator`, `fn_p_stAffectOperator` | 0x6a390, 0x69994, 0x69b20 | "field not found" error when the read returned 1, instead of 0 | — | verified on the bench; the random bench did not go through this path |
| `fn_p_st3DProc` | 0x62df4 | rotation passed to the dynamics when there was a channel, instead of when there is none | title screen camera frozen | verified on the bench |
| `fn_p_stCollisionWP` (condition 86) | 0x34d20 | returned 1 outside the waypoint's radius instead of inside | camera frozen sideways, underside of the terrain visible (Intro_15) | graft on 5 snapshots; the random bench reached the comparison only once in 4,001 |
| `fn_p_st_UserEvent_IsSet` (conditions 43, 44), `fn_p_stMiscCondition` (case 85) | 0x35a80, 0x36290 | false when the storing **succeeded** instead of failing | projectiles of the Hoodlums never fired | graft with constructed nodes: original 1, old C 0 |
| `fn_p_stAffectOperator` | 0x697a0 | every **successful** write of a field became a fatal error (error 34, then exit) | game closed at the first ledge grab | graft on `snap_v6b` with constructed nodes |
| `fn_p_stMiscFuncOnTypeOfWP`, `fn_p_stMiscProcOnTypeOfWP` | 0x46650, 0x591c0 | first argument read as a list of types instead of a graph | no lines, no texts, no ending cutscene of Intro_10 | assembly unchanged (32-bit view identical) |

The last case is an error only in 64 bits: in 32 bits the two reads fall at the same offsets. The events of Murfy's
flight in Intro_10 are carried by the **types of the nodes of a graph** of 143 nodes; bit 15 (node 113) launches the
ending cutscene (same document).

`docs/en/decompilation.md` lists other inverted conditions found before the native build, through captures and grafts:
twelve at wave 10 (including `LNK_fn_p_DoBehaviour`, `fn_p_stWorldMapProc`, `MEC_fn_vClimbObstacleManagement`), two in
`fn_p_st3DProc` and `fn_p_st3DFunc` through the capture of moor_60 (`docs/en/decompilation.md`,
"Bench on real game states").

### The functions that were missing

Some AI functions had never been written; the interpreter skipped their arguments without storing anything
(`docs/en/portage_natif.md`, "First games played"):

* **functions 268 to 270**, `fn_p_stVectorAndAngle` (0x41be0): Murfy trembled during the Intro_15 tutorial, his
  direction changing from one frame to the next. Written, verified on the bench (2,504 cases) and by graft (385
  identical cases, 97% coverage);
* **function 298**, `fn_p_stComputeRebondVector` (0x42180), bounce of a speed on a wall: written, verified on the
  bench;
* **functions 173 to 180** (`fn_p_stCloserWPInGraph`) and **procedures 680 to 692** (`fn_p_stMultiPlayerProcedure`):
  written and verified, for the title screen camera;
* **procedure 70**, reported as "not written", is `fn_p_stNoneProcedure` (0x661f0), which returns the node as is
  (`git log`, commit `39a727e`).

The **fields** read by the AI also suffered from the 32-bit views: `fn_ucGetFieldSpeed` (0x6be80, field 2) read the Z
component of the speed at the 32-bit offset, and picked up the X speed in the native build; Rayman's glide converged
toward −0.20 m/s instead of −4 m/s. `fn_p_LinkControl` (0x5e620) wrote a flag into the low half of a pointer. Measured
after the fix: convergence toward −4.0 m/s (same section).

### Confirmed by playing

Several of these fixes were noted "to be confirmed by playing". On 2026-12-13, on the Mac version, the following are
confirmed: the end of Intro_10 with Murfy piloted up to the fork, the missed lum picked up on the next lap, grabbing
onto ledges, and two of Rayman's powers (`docs/en/portage_natif.md`, "Games played").

### An input that the AI read in vain: the right stick

The camera AI reads two actions at each frame, `Action_Pad0_AxeZ` and `Action_Pad0_AxeV`: the right stick of a
gamepad. But in the Mac version, `INO_fn_wRealReadJoystick` (0x134c30) stores only the X and Y axes: these two values
stay at zero, and the right stick does not turn the camera (`docs/en/bugs_originaux.md` §1). Under `R3_NATIVE`, the Z,
Rx, Ry and Rz axes are stored too, without changing the PowerPC assembly (`docs/en/portage_natif.md`,
"The game on Vita"). The scripts themselves were not touched: the right-stick camera was provided for by the data
(chapter 10).

### The AI's errors

The Erm module receives the AI's errors; the messages are empty in this version. An error with a number below 67 calls
the exit callback, then `exit`: that is how error 34 of `fn_p_stAffectOperator` closed the game cleanly, without a
signal (`docs/en/portage_natif.md`). The native build writes `[erm] error N module M …` in the log. The ERM 73 warning of
Knaar_70 ("not in the list of always active objects") comes from the data, not from the port: the function reports it
then clears it, with no other effect, like the original (same document, "Risks for the rest of the game").

### Bugs of the original in the AI

A few entries from `docs/en/bugs_originaux.md` §1:

* `fn_ucSetFieldValue` (0x744d0) does not check the field identifier: beyond 20, it reads other tables;
* the speed procedures 227 to 231 (`fn_p_SetMechanicSpeedReal`, 0x5fa10) write into the **imposed** speed instead of
  the added speed, where their neighbor 221 writes;
* `fn_p_stPrepareMorphMT` (0x6ce30) reads the targets with the mind of the **second** character;
* `LNK_fn_p_FollowLinkDirection` (0x922f0) computes a perso that it never uses.

### The names from the HD version

The Mac data name neither the behaviors nor the states. The debug `.lvl` files of the HD version do name them; carried
over to the Mac offsets, they cover 1,705 AI models out of 1,729 and 10,719 behaviors (`docs/en/format_dbg_hd.md`,
"In brief"). The native traces (`R3_TRACE_CAM`, `R3_OBJ_DUMP`) write Mac offsets that are named with
`build/hd/noms_<zone>.json`. Nothing is named for the design variables, the macros, the waypoints and the sounds.

### What the HD version changed in the AI

Measured on 2026-12-14 (`docs/en/plan_ameliorations.md` §4.5; `docs/en/hd_niveaux.md` §1):

* **the numbering is the same** for keywords, conditions, operators, functions, meta-actions and fields, over more
  than 350,000 nodes compared. Only the procedures are shifted: a procedure inserted at identifier 97 pushes all the
  following ones by one rank;
* **three procedures and one function are specific to HD**: 877 and 878 are used for achievements and trophies; 97 and
  function 451 have a role that is "not established". The HD level converter replaces them with empty entries;
* of 10,871 matched behaviors, 10,015 are identical (92%) and 64 are once the achievement calls are removed. The other
  792 differences mostly serve achievements, the gamepad and the interface of the consoles; no obvious bug fix was
  spotted.

### Debugging tools

According to `docs/en/portage_natif.md`: `R3_TRACE_FIELD=1` (each read or write of a field by the assignment, with the
rule and the reflex), `R3_TRACE_DSG=perso:i,j,…` (design variables), `R3_DEBUG_BIT=perso:bit@trame` (set an AI bit),
`R3_DEBUG_NOFN=id`, `R3_TRACE_CAM=1` (behavior changes of each actor).

## Where it lives

| | |
|---|---|
| the types and the dispatch | `src/ai/ai.h`, `src/ai/ai.c`, `src/ai/ai_batch.c` |
| the interpreter | `src/ai_interp/` (`interp.c`, `dsgvar.c`, `lists.c`, `refs.c`, `table_actions.c`, `cam_shooter.c`) |
| conditions, functions, procedures, operators | `src/ai_fn1/`, `src/ai_fn2/` |
| engine side | `src/ai_engine/` |
| the comparison with the HD version | `tools/hd/ia_hd.py`, `tools/hd/ia_diff.py`, `docs/en/hd_niveaux.md` |
| the identifiers used | `tools/ai_usage.py` → `build/ai_usage.json`, `build/ai_idmap.json`; `tools/uncaptured.py` |
| the HD names | `tools/hd/dbg.py`, `tools/hd/noms.py`, `build/hd/` |
| the traces | `port/glue/r3_fieldtrace.c`, `r3_camtrace.c`, `r3_hudtrace.c`, `r3_objdiag.c` |
| the findings | `docs/en/portage_natif.md` ("First games played", "Games played"), `docs/en/couverture_captures.md`, `docs/en/plan_capture.md`, `docs/en/bugs_originaux.md` |

## What is not established

* **Several types of values and nodes** are named "assumed" in `src/ai/ai.h` (subroutine 41, frequency, procedure,
  superobject, capability, graph).
* **The targets of a few `void *`** remain unknown: nodes 21, 26, 28, 31, 35; variables 14 and 23; SAI copies
  (`docs/en/portage_natif.md`, wave 17).
* **The 402 AI functions absent from the data** will never be verified on a real state
  (`docs/en/couverture_captures.md`).
* **The switches**: a C procedure that handles dozens of identifiers is reached only for some of them; only reading
  the `case` tells which identifier leads where (`docs/en/plan_capture.md`, "Limits").
* **Effects tied to animation events may come back** after the fix of condition 43, which is used in most levels
  (`docs/en/portage_natif.md`): not recorded.
* **Not yet tried in the native build** as of 2026-12-13: the bosses, the mini-games and bonus levels, the worlds
  after Wood_11 (`docs/en/portage_natif.md`, "Games played"); their scripts have therefore not been seen at work.
* **The role of procedure 97 and of function 451** of the HD version (`docs/en/hd_niveaux.md` §1).
* **The bench does not see everything**: it let through each of the errors in the table above; other inverted
  conditions on rare values remain possible (chapter 12).
