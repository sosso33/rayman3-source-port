# Rendering of Rayman 3 Xbox (2003): what the Xbox does beyond the PC and the Mac (study of 2026-12-14)

*[Version française](../xbox_rendu.md)*

Goal: understand the effects specific to the Xbox version before reproducing them ("restored" profile of
`plan_ameliorations.md`). Everything is described in our own words; nothing from the executable or the data is copied into the repository.

## 1. Sources and method

- **Executable** `default.xbe` (x86 32-bit, base 0x10000) from the user's extraction, read by
  `tools/xbox/xbe.py` (sections, strings, cross-references, disassembly with capstone). The addresses cited
  here are virtual addresses of this executable.
- **In-game traces**: the Xbox version runs in xemu (the user's firmware, disc image made by
  `extract-xiso -c` from the extraction). The QEMU monitor of xemu (`-monitor tcp:127.0.0.1:PORT,server,nowait`)
  enables the traces while the game runs: `tools/xbox/xemu_trace.py` captures about one frame of GPU
  commands (`nv2a_pgraph_method`, render targets), `tools/xbox/nv2a_passes.py` summarizes them per pass (target,
  draws, textures, blending, depth, combiner stages).
- **Shader formulas**: the copies of the Xbox sources shipped with Rayman 3 HD (`psm/*.psh`, `*.vsh`,
  `shaders_hd.md` §3.5) give the computations; the traces give the values actually used.

The xemu monitor has no `screendump`; `pmemsave` wrote nothing here. The traces do not contain the
vertices (arrays read by the GPU from memory).

## 2. Xbox image

- 640 × 480, triple buffer, **no antialiasing** (`aa:0`), DXT1/DXT5 textures without mipmaps.
- Order of a frame: opaque scene → (mirror, §5) → glow sources in a separate buffer → transparent objects
  of the scene → glow blur → composition → interface.
- The character shadows are stencil shadow volumes (z-pass, increment then decrement, color
  off), as on Mac (`gli_shadowvol_v9.c`): no difference.

## 3. Glow

**What.** The luminous objects (lums, flames, effects…) get a halo that flickers gently.

**Which textures.** Those listed in the `.spc` of the level (`gamedatabin\<niveau>\<niveau>.spc`, third
section; a line starting with `;` is ignored) get the texture flag 0x8000 at load time.
65 distinct textures over the game, `charact\newredlum.tga` at the top.

**Passes** (targets and values read at the start of level 2):

| Pass | Source → target | Samples (offset in source pixels) | Blending | Weight |
|---|---|---|---|---|
| sources | marked objects → 640×480 buffer | texture × vertex color | additive (srcA, 1), scene depth tested, not written | 1 |
| 1 | 640×480 buffer → 320×240 | 4 diagonally (±2.8, ±2.8) | replaces | average × 1 |
| 2 | 640×480 buffer → 320×240 | 4 in a cross (±4, 0), (0, ±4) | additive | average × 1 |
| 3 | 320×240 → itself | 4 diagonally (±1.4) | additive (srcA, 1) | average × g |
| 4 | 320×240 → screen | 4 in a cross (±2) | additive (srcA, 1) | average × g |

Shader of passes 1 to 4: `Glow` (4 reads weighted by 0.5, multiplied by the vertex alpha, which carries
the weight; offsets in vertex shader constants). Bilinear filtering.

**Settings and flicker.** The glow object (pointer at 0x3d589c, built at 0x6c130) keeps two reals:
intensity *a* and amplitude *b* (0.3 and 0.12 by default, if the `.spc` is missing; section `[Glow]` of the `.spc` otherwise,
read at 0x6ccb0 and stored by 0x6cc70). At each frame outside pause (0x6c370), the game draws a uniform number in
[*a* − *b*, *a* + *b*] (`rand()` / 32,767) and averages it with the value of the previous frame: g = (g + draw) / 2.
g is copied as is into the alpha of the color of passes 3 and 4 (0x6ca53): it is their weight. Observed: 0.08 to
0.14 from one frame to the next, at the start of intro_15 (*a* = 0.1, *b* = 0.07). [Glow] 0 0 turns the effect off (BonusTXT, Fact_22, menumap, Sk8).

**Cost.** One 640×480 buffer, one 320×240, 4 short full-screen passes and the luminous objects drawn twice:
compatible with the Vita (remaster target ≥ 30 fps).

## 4. Effects chosen by the texture names

At load time, the Xbox looks for markers in the texture names (case ignored, two spellings tested):

| Marker | Effect | Code |
|---|---|---|
| `waterfx` | dynamic water (§4.1), flag 0x1000 of the element | test at 0x626d0, call at 0x5f2bd |
| `_reflect1` | reflection of type 1 (flag 0x10, texture layer set to 9) | 0x416d0, call at 0x417a7 |
| `_reflect2` | reflection of type 2 (flag 0x20) | same |
| `_heatfx` | heat (flag 0x08, layer set to 9) | same |

**The Mac data carries the same markers**: `tex32.cnt` contains `sfx\cartoonwater_waterfx`,
`factory\fac_waterfx`, `tower\tow_waterfx`, `knagrott\kna_waterfx`, `lande\lan_waterfx`, `sfx\greenblob_waterfx`,
`sfx\redblood_waterfx`, `factory\fire_heatfx`, `sfx\fire_heatfx`, `maraisbego\mar_eau3_reflect1`,
`lande\lan_reflect1/2`, `templeptz\ptztow_a_reflect1/2`… (and `_xb` variants). The Mac engine recognizes
the same names: `waterfx` (`src/fx`, §4.1), `_reflect1/2` and `_heatfx` (`src/gli/gli_dx8.c`, `src/hea`). No Xbox
file is therefore needed.

Xbox levels that use them: water — intro_10, intro_15, wood_11, Wood_19, commando, flash_10, Tower_10/20,
Fact_22/34/40/50, Knaar_10/30/45, Moor_00/30; reflections — Swamp_50/60/81/82/83, Tower_30, moor_60; heat —
no level.

### 4.1 `waterfx` water

**Common to the Xbox and the Mac**: the Mac engine has the same effect (`src/fx/fx_v12.c`, `fx_v13.c`: `C_WaterFx`, called
for every element that has a texture containing `waterfx`), already in the port. xemu trace of December 15 (waves
in the water of Intro_15): the grid replaces the element (a single water draw per frame, triangle strip, vertices
of 24 bytes position, color, coordinates), texture `…_waterfx` repeating (WRAP) × vertex color, blending
srcA, 1 − srcA, standard vertex shader; the texture coordinates are the sums of the heights / 1024:
at rest, the whole grid reads the same corner of the texture, the ripples make the read position slide (ripple palette).
What follows is the reading of the Xbox code, consistent with the Mac.

Xbox: for each marked element, a simulation object (0x114 bytes, list at 0x3d6248, creation at 0x62540,
initialization at 0x61850): bounding box of the surface, grid of about one cell per 0.65 unit; each point
of the grid is kept if it falls in a triangle of the element (test at 0x61110, alpha of the grid vertices:
mask); its own vertex buffers (24 bytes: position, color, two reals) and index buffers.

Simulation (0x61ed0), outside pause, **one frame out of two**:
1. swap of the two height grids (16-bit integers);
2. the grid follows its object if it moves;
3. **wake** (0x61d60, called with 400): if the main character (position at 0x531730) is in the box and
   below the top of the water, on a cell of the mask, three cells (its own, the one to the right, the one below) receive a
   random value in [−200, 200];
4. **rain** (if the field +0x88 is set): ⌊0.2 × width⌋ drops per step, each at a random cell away from the edges,
   three cells increased by a random amount in [−a, a] (a at +0x8c);
5. **wave** (MMX, saturated): h' = (3·(left + right + up + down) ≫ 3) + (h ≫ 1) − h_old, then
   h' ← h' − (h' ≫ 5) (damping 31/32);
6. for each point, the two reals of the vertex receive (h[i−1] + h[i]) / 1024 and (h[i] + h[i−L]) / 1024
   (L: width), the texture coordinates of the grid;
7. edges reset to zero.

Drawing (0x62340): the grid, in triangle strips, with the material of the element. At rest, the coordinates
are zero; the ripples shift the read position in the texture `…_waterfx`: ripple reflections that appear
in Rayman's wake (and under the rain). Nothing special on the GPU side: everything is computed by the processor
(low cost, one grid per surface, one frame out of two).

A direct perturbation also exists (0x61590, list traversed at 0x625c0, position and intensity given):
three random cells in [−s, s].
### 4.2 `effect1`: drops on the lens

**Disabled feature**: the flag that enables it (0x1f0004) is reset to 0 on level change (0x41b9d) and at each
pass through 0x9ee20 (`ebx` zero), and nothing sets it to 1 (the two other mentions of the value are identifiers
of a table). The commercial version therefore never shows these drops (video of Swamp_60 without drops). The port
restores them as an option (`XboxLensDrops`), outside fidelity.

`effect1` (`texbem` relief, shader at 0x4fefdc) is used for the **water drops on the lens**. A table of 60 drops
in screen coordinates (0x4ff0c0, 20 bytes per drop): at birth (0x44640), random lifetime in
[0, 99] frames, random position in 640 × 480; at each frame (0x446c0), the opacity decreases from 255 to 0 over the
lifetime and the drop moves down one pixel about one frame out of two; a dead drop is reborn as long as the
number of live drops stays below (rain × 60 / 100). "rain" is the number of rain drops drawn in the
frame (stored at 0x502d6c by the rain drawing, 0x4efc0): the drops on the screen follow the shower. Effect
active if the flag 0x1f0004 is set, which never happens (above). Each drop is a fan
quad (0x447b0) in the player's window, alpha = opacity / 2, which distorts the image behind it through a
relief texture created at startup (0x444c0, settings 5 and 0.18). Drawn after the screen filters (§4.3), at
each frame (0x44c80).
### 4.3 Screen effects driven by the script

**Filters.** One word of flags per player window (0x3d5ae8): 0x100 negative, 0x200 black and white (luminance
threshold 0.5), 0x400 grayscale (luminance 0.3/0.59/0.11), 0x1000 and 0x2000 (outlines `Edge1` and `Edge2`);
the low nibble, with a value at 0x3d5ad8, sets the blur (0x42b30, 0x43a80). One full-screen pass (0x42cf0) with the
chosen shader (0x43070), at each frame before the drops (0x436b0, which also contains the `blur` pass).
Set by 0x42b70 (code 1 to 255 through a dispatch table, 0 clears).

**Adjustable effect.** A screen effect object (pointer at 0x3d59a0, built at 0x5dc70, set by 0x5dba0,
drawn by 0x5c9b0) has two variants: type 2 (0x5c9d0: copy of the image, shaders `Mirrors` then `Glow`, then
`AutoGlow`) and type 1 (0x5d270: `Mirrors` then `AutoGlow0`). Settings: a color (three values), an
intensity and a contrast; for type 1, the intensity chooses the contrast (0.1 → 0.56; 0.2 → 0.5; 0.5 → 0.65;
otherwise 0.55) and the second setting is taken as negative. Turned off on level change (0x8cfe2).

**Triggers: the special effect types.** The dispatch 0xa3a00 is the engine's effect launcher (number,
position, direction, size; Mac equivalent: `AGO_vAddParticleContd`, `src/ago/ago.c`). The types that the Mac classes
as "no effect" (5000 to 5013, 7001, 7002, and other smaller ones) are, on Xbox, screen effects there; the level
scripts, which are common, launch them on both machines. Observed: 2027 motion blur (intensity = size);
5002 and 5011 adjustable effect (types 2 and 1); 5007, 5008, 5010 second effect (0x60780); **5013 `Edge2` outlines**
(code 5 of 0x42b70, flag 0x2000) if the size and the x of the position are non-zero, otherwise everything is cleared (code 255);
5001, 5004 to 5006, 7001: nothing. Codes of 0x42b70: 1 negative, 2 gray, 3 black and white, 4 `Edge1` (0x1000),
5 `Edge2` (0x2000), 255 clear. The dispatcher 0x442da draws the outlines (0x43670 → 0x430c0, 4 reads at the
corners at ± ½ pixel), otherwise the drops, then negative, gray or black and white (0x43070), then the blur (low bits, 0x43a80).
`Edge2`: e = 1 − min(4·(4ΔL₁)², 1) − min(4·(4ΔL₃)², 1) (luminances 0.3/0.59/0.11 of stages 1 and 3 against stage 2,
intermediates clamped to [−1, 1]) × (2·L₂ + 0.35 × color of stage 0): almost gray image, dark outlines.
Video of the Xbox version: when a cage of teensies is freed, the image switches to desaturated outlines during
the display of the freed cages, interface not filtered (effect applied before the 2D). The additive blue overlay of the PC and Mac versions for the same moment (`sfx\freeze_back.tga`, full-screen 2D) does not exist on Xbox (absent from its `fix.lvl`): the outlines replace it.

**To read**: the second effect (0x60780), and the levels and scenes that launch each of these types.

## 5. Reflections

Same principle as the Mac (`src/sct/sct_mirror.c`: camera symmetric with respect to the mirror plane, sector
redrawn, z cleared, then mirror object and scene), with one difference: **the reflection is rendered separately then
copied back slightly blurred**. Trace on a calm water of level 2 (reflection of the scenery visible on screen):

1. clear of the image (color, z, stencil);
2. the scene seen in the mirror (faces flipped: scenery, then luminous objects) is drawn in the 640×480 buffer that the
   glow reuses later;
3. clear of the z and the stencil;
4. a full-screen quad copies this buffer into the image, without blending, with the shader `Mirrors`: average of 4
   reads (the pixel itself and three points at a distance of 1.5 pixels, at 120°: (0, −1.5), (±1.299, 0.75)),
   then color correction by the shader constants (contrast and correction color; values of
   this scene to be decoded);
5. the normal scene is drawn on top: the reflection stays visible where the translucent water lets it show.

The buffer is then cleared again for the glow sources. For us: render the mirror in a separate image (instead
of the final image), copy it blurred with 4 reads, then the rest as on the Mac.

## 6. Grading

Done in the port (`XboxGrading`, `XboxDataDir`, `shaders_hd.md` §6): fixed HSL adjustment then per-level curves
of the `.spc`, on the baked lighting only. The light sources do not go through it: on a darkened
and more saturated scenery, they stand out more (impression confirmed in game in xemu), all the more with the glow.

## 7. To do

1. Reflections (§5): correction constants of `Mirrors`.
2. Screen effects (§4.3): second effect 0x60780, levels and scenes that use each type.
3. Heat `_heatfx` (no Xbox level uses it).
4. Character shaders (`C_PERSO`, `A_PERSO`, `T_PERSO`, `C_PERSO_AM`, around 0x67dba): compare with
   the Mac lighting.
