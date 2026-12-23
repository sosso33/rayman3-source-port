# 8. Rendering

*[Version française](../08-le-rendu.md)*

← [Contents](README.md) · previous: [2D menus, cutscenes and videos](07-menus-cinematiques-videos.md) · next: [Sound](09-le-son.md)

---

## In short

The engine draws through an internal graphics library, the **GLI**. On PC, the GLI talks to Direct3D 8, the Windows
graphics library, and uses only its "fixed pipeline": no shader programs, just ready-made settings for lighting, fog
and texture blending. On Mac, that Direct3D 8 did not exist: the port's IndirectX layer translated it to OpenGL. So it
is **fixed-function Direct3D 8**, as IndirectX imitated it, that the port must reproduce; not the Xbox version, and
not the HD version.

The native port keeps all the GLI code intact. In place of the real library it supplies a **fake Direct3D 8**, which
accepts the game's calls, keeps the textures and states, and translates each draw to a small rendering interface of
its own. A **backend** implements that interface; today there are three: an empty backend, which counts the calls, a
**Vulkan** backend, which runs on macOS through MoltenVK, and a **GXM** backend, for the PS Vita.

The Vulkan backend emulates the fixed pipeline with a single pair of shaders, parameterized at each draw. This
emulation was expensive at first on Apple's graphics processors, which draw by tiles. Two changes made it light:
keeping the transparency test only when it is needed, then **specializing** the shader for each combination of
settings. The game holds 60 frames per second in 4K on an entry-level MacBook Air M3. On the Vita, the processor is
the limit: a separate **render thread** gave it back a good part of its time.

The work mostly consisted of finding out what IndirectX did differently from a real Direct3D: the byte order of
images, poorer hardware capabilities that turn off some water effects, a call with a zero stride that would have been
invisible on Windows. And of fixing decompilation errors that only showed in the picture: black water, swapped colors,
flickering surfaces.

On a wide screen, the 3D shows more scenery, and the interface keeps its original shape, in the center. On top of this
faithful rendering, the port offers **optional effects**, off by default, taken from the 2003 Xbox version (halo on
bright objects, blurred reflections, a tint specific to each level…), and finer textures supplied by a "pack" that
everyone builds from their own copies of the game.

## In detail

### The GLI and its neighbors

`src/gli/gli.h`: graphics library, materials, lights, cameras, projection. Around it, according to
`docs/en/decompilation.md` (wave 4, "display" batch): GLD (rendering devices and viewports), GLIDX8, TEX (textures), GEO
(geometry), VIG (vignettes), HEA (heat), WAT (water), SHW (shadows), PIC, LUM, M2D. The Direct3D 8 path itself is in
`src/gli/gli_dx8.c`, with the COM method tables in `src/gli/gli_dx8.h`.

`MAT_tdstTransformation` is 0x54 bytes, not 0x50 as the template says: everything that follows an embedded
transformation is shifted by 4 in `GLI_tdstCamera` and `GLI_tdstLight` (`src/gli/gli.h`).

### What the GLI sends to Direct3D 8

`docs/en/shaders_hd.md` §2.4 summarizes, according to `GLI_DX8_vUseCurrentLightSet`:

| case | material sources | lights |
|---|---|---|
| object with RLI (precomputed per-vertex colors) | diffuse and ambient = vertex colors, emissive = material | diffuse × 0.5 |
| object without RLI | everything from the material | diffuse × 0.5 |
| character | same as without RLI; diffuse × 0.75 or × 0.5, emissive × 0.5 | × 0.5; point lights ignored; type 8: × 0.25 |
| world sprite, RLI without light | lighting off | — |

The stage combinations: scenery in `MODULATE`, light map in `MODULATE2X` on stage 1; characters and highlighting in
`MODULATE2X`. Half-intensity lights multiplied by two give the same result as the Xbox: "both versions share the same
color scale" (same section).

Other original behaviors, to be kept (same document, "Points checked without difference"): linear per-vertex fog, set at
startup; fog start extrapolated to zero density; fog color halved for characters; light types 4, 5 and 6 never
transmitted.

* **Chrome** is a reflection sphere in camera space: coordinates taken from the normal, texture matrix with a scale of
  0.5 and an offset of 0.5 (§3.1).
* **Shadows** are **stencil volumes**, built by the processor (`fn_vComputeNewVerticesForNode`,
  `src/gli/gli_shadowvol_v9.c`); the renderer only has to provide the stencil (§3.4).
* **Deformation and morphing** are done by the processor: nothing to emulate (§3.2).

### The menu trace

Before the backend was written, the interface was redesigned from the trace of the game's calls over 600 frames of the
menumap (`docs/en/portage_natif.md`, "Port layer", Rendering): `DrawIndexedPrimitive` only, plus 14
`DrawPrimitiveUP`; vertex formats 0x144 (2D, about 200 draws per frame), 0x352, 0x312, 0x112, 0x002 (shadow volumes)
and one declaration with two streams; textures R8G8B8, A8R8G8B8, X8R8G8B8 from 128 to 512, 5 to 10 levels; blends
ZERO/ONE, SRCALPHA/INVSRCALPHA, DESTCOLOR/SRCCOLOR, ONE/ONE; INCR/DECR stencil for the shadows; linear per-vertex fog;
a single directional light.

Later, a trace over eleven levels showed only texture operations 1 to 5, and no `BUMPENVMAT` state: the untranslated
operations (`PREMODULATE`, `BUMPENVMAP`, `BUMPENVMAPLUMINANCE`) are **never requested**. All the game's code
(`src/gli`, `src/wat`) sets only `DISABLE`, `SELECTARG1/2`, `MODULATE`, `MODULATE2X`, `ADD` and `BLENDCURRENTALPHA`,
all of them translated (`docs/en/portage_natif.md`, "Risks for the rest of the game").

### The port's rendering interface

`port/render/r3_render.h` is what a backend receives. Its conventions:

* Direct3D matrices (row vector), 16 floats stored row by row;
* colors 0xAARRGGBB; textures in B8G8R8A8, or in a Direct3D 16-bit format if the backend accepts it
  (`R3REN_TextureFormatSupported`: GXM yes, Vulkan and null no); the emulation converts the others before upload;
* Direct3D 8 enumerations kept as they are in the state;
* screen coordinates in back buffer pixels, origin at top left, pixel centers at integer coordinates (Direct3D 8
  rule).

The compact fixed-pipeline state (`R3REN_State`) carries blending, depth, faces, stencil, alpha test, fog, lighting and
four texture stages with their samplers (`docs/en/portage_natif.md`). **No code outside a backend calls a graphics API.**

What a backend may be unable to do is a **capability**, queried with `R3REN_Supports`: sharing the back buffer's depth
with another target, copying the current frame, applying the Xbox screen filters. The common code tests the capability,
never the backend's name; Vulkan and GXM have all three, null none (`docs/en/portage_natif.md`,
"Effect passes and Xbox glow").

### The fake Direct3D 8

`port/glue/d3d8.c` is compiled on the game side: its method tables are at the exact place where the reference code
calls them. Resources live in ordinary memory (`Lock` returns a real pointer). Modified texture levels are converted
and uploaded at the first draw that binds them; the state is rebuilt at each draw; `GetFrontBuffer` is a readback
(file header; `docs/en/portage_natif.md`).

**The IndirectX differences to reproduce** (`docs/en/bugs_originaux.md` §5; `docs/en/portage_natif.md`):

* `GLI_fn_vBlitSurfaceForBlitInBackBuffer` calls `DrawPrimitiveUP` with a **stride of 0**. IndirectX takes the size of
  the current vertex format; a real Direct3D would repeat the first vertex. The fake Direct3D does as IndirectX does;
* the images passed to `D3DXLoadSurfaceFromMemory` in 16 and 32 bits are in **PowerPC words** (the Mac's 8888 GF files
  arrive as A, R, G, B); so are the copy surfaces (Ubi Soft logo, loading vignettes, AGO images): they turned yellow
  before being read this way;
* **24-bit** images: the Mac's GF loader stores the file's planes in reverse order in each pixel. In 24 bits, this
  gives R, G, B, which IndirectX read as a big-endian word. As long as the port did not swap them, red and blue were
  exchanged on most scenery and characters: red lums turned blue, bluish forest (`docs/en/portage_natif.md`,
  "Red lums blue, bluish forest", fixed on 2026-12-10);
* **the capabilities**: MaxStreams 8, no perspective correction announced, not certain texture operations together. From
  this the game deduces `HEA_g_bCapsOk = WAT_g_bCapsOk = 0`: water ripples and light reflections **off, as on Mac**.
  `R3_CAPS_PC=1` gives back the capabilities of a PC. The Mac texture reductions (sampled pixels, empty 1 × 1 level)
  are still used as in the original (same document, "IndirectX capabilities"). The loss is theoretical: these effects
  target the `watereffect` and `_heatfx` textures, which no Mac level uses (read from the `.lvl` files). Rippling water
  (`…_waterfx`), grass and fire are different code, `src/fx/`, active on Mac as in the port (same document,
  "Effect passes and Xbox glow").

**Memory.** A copy of each texture was kept in main memory; it is now freed as soon as the game finishes writing a
level, and a later access recreates an empty one (the game always rewrites a whole level; a readback would be reported,
and never has been in the levels tested). Live game memory in Wood_10: 120 → 95 MB (`docs/en/portage_natif.md`,
"Memory"). In 32-bit mode, the Mac's mode, the textures are in 24 and 32 bits. The game's 16-bit mode (`BitDepth=16`,
archive `tex16.cnt`) saves space only if the backend keeps those formats: GXM does (below).

**PC data.** Its images are read like the Mac's, and the title screen has the same colors with both sets of data; the
`R3_TEX_NATIVE_WORDS` switch is not needed (`docs/en/portage_natif.md`, "PC data").

### The Vulkan backend

`port/render/vulkan/` (`docs/en/portage_natif.md`, "Port layer"; header of `r3_render_vulkan.c`):

* **Vulkan 1.1**, with no dependency on a platform; on macOS, MoltenVK, with the portability extension when the driver
  announces it; the window and the surface come from the host; without a window, off-screen rendering;
* the game draws into an **off-screen back buffer** at its own resolution (color, depth and stencil), copied to the
  swapchain at presentation, scaled, with proportions kept;
* an **uber-shader** (`r3_fixed.vert` / `r3_fixed.frag`) emulates the fixed pipeline from a uniform block written at
  each draw; a **pipeline cache** by key (vertex layout, primitive, blending, depth, stencil, faces);
* **ring buffers** for vertices, indices and uniforms, per frame in flight (two frames); textures uploaded through a
  staging buffer before the frame.

**`invariant gl_Position`.** The game redraws the same geometry in several passes (texture, next stage, light map) with
an "equal" or "less than or equal" depth test. Under MoltenVK, the vertex shader compiled per pipeline did not always
give the same depth: whole triangles flipped from one frame to the next on the pillars of the Intro_15 door. The
`invariant` keyword solved it; thin streaks remain where the data has nearly coplanar faces (`docs/en/portage_natif.md`,
"Multiple passes fighting each other").

**The normal matrix.** Fixed-function Direct3D 8, like IndirectX's fixed-function OpenGL, transforms normals by the
**inverse transpose** of the world-view matrix; the game turns renormalization off. The shader transformed them by the
matrix itself: for an object of scale s, diffuse lighting was wrong by a factor of s². The game's code already
multiplies the light color by the object's maximum scale, an exact compensation for a normal reduced to 1/s, which
doubled the error (`docs/en/shaders_hd.md` §2.5, difference É1). The fix is applied (`git log`, commit `17914b2`). The
document made it the "first suspect" for the bluish or purple tint of the stones in Intro_10.

### Performance

Measurements of 2026-12-11 on a MacBook Air M3 (10-core GPU, MoltenVK), `-O2` build, off-screen rendering, Rayman
standing still at the starting point (`docs/en/portage_natif.md`, "Performance, high resolution and risks for the rest of the game") — frames per second without a limit,
and in parentheses the GPU time in ms per frame:

| level | 1024×768 | 1920×1080 | 2560×1440 | 3840×2160 |
|---|---|---|---|---|
| Wood_10 | 790 (1.2) | 352 (2.8) | 208 (4.8) | 95 (10.5) |
| Swamp_60 | 616 (1.6) | 256 (3.9) | 149 (6.7) | 109 (9.2) |
| Sea_10 | 803 (1.2) | 339 (2.9) | 203 (4.9) | 94 (10.6) |
| Knaar_70 | 652 (1.5) | 281 (3.6) | 165 (6.1) | 72 (13.8); 45 (22.2) at the end of the series, machine hot |

About 380 draws per frame, 30 to 60 pipelines, a single render pass per frame. The cost is **entirely on the GPU** and
follows the number of pixels; the processor stays under about 1.3 ms per frame on one core.

**Main cause: the `discard` of the alpha test**, present in the only pixel shader. On a tile-based GPU, a shader that
may reject a pixel prevents hidden surface removal: each overlapping layer is computed in full. Three changes followed
(same section):

1. **two variants of the pixel shader** (2026-12-11), compiled from the same source; the variant with `discard` is used
   only if the alpha test is active with a function other than "always". Picture unchanged by construction. In 4K:
   Wood_10 10.5 → 5.3 ms (95 → 183 fps), Sea_10 10.6 → 7.6 ms, Knaar_70 13.8 → 10.5 ms, Swamp_60 9.2 → 8.6 ms;
2. **one specialized pixel shader per pipeline** (2026-12-12): the stage operations, their arguments, specular and fog
   become specialization constants, which are part of the pipeline key; the compiler keeps only the useful path.
   Verified by a temporary test that compared the constants with the uniform block at each draw, on seven levels and
   the menu: no difference over hundreds of thousands of draws. Measured in 4K **on a machine loaded by another
   program** (absolute values higher than the table, alternating comparison): Wood_10 14 → 2.1 ms, Swamp_60 7.2 → 2.2,
   Sea_10 21.8 → 3.2, Knaar_70 24.6 → 4.7. Pipelines go from 44 to 65 in Wood_10; the total creation time does not
   change (a specialized shader compiles faster);
3. **clearing at the start of the pass** (2026-12-12): a clear of the whole target before any draw opens the pass with
   `loadOp` CLEAR, instead of a `vkCmdClearAttachments` that MoltenVK translates into a full-screen draw. Gain not
   measurable on a loaded machine, picture unchanged. `storeOp` DONT_CARE for depth is not done: a texture render
   target or a mirror can cut the pass and reopen it.

**4K holds 60 frames per second** on an entry-level M3, only just on Knaar_70 with the machine hot, according to the
table from before these optimizations (same section).

**Frame pacing.** Two causes of stutter, unrelated to the GPU, were found on 2026-12-13: the game's adaptive
synchronization, which caps at 36 frames per second for about 1.6 s after a single slow frame (off by default, setting
`AdaptiveSync`), and macOS sleeps that are about 2 ms too long, fixed by giving the game thread the system's "real
time" policy (`docs/en/portage_natif.md`, "adaptive synchronization" and "Built-in profiler"; chapters 2 and 11).
Wood_10 in 3024 × 1964: median frame from 18.3 to 16.65 ms.

### The GXM backend (PS Vita)

`port/render/gxm/` (`docs/en/portage_natif.md`, "GXM rendering for the Vita"):

* **shaders written from the state.** Instead of a specialized general shader, `r3_gxm_shaders.c` composes a Cg source
  in which everything the state fixes is hard-coded, with the computations of `r3_fixed.vert` and `r3_fixed.frag`. The
  source is compiled **on the console** by Sony's compiler (`libshacccg.suprx`, supplied by the user, never in the
  repository), then cached in the user's folder;
* **16-bit textures kept as they are**: half the space of converted ones;
* GPU memory in two pools, rings per frame in flight, three display buffers; fixed state applied only when it changes;
  copy of the stable vertex buffers kept in GPU memory, redone at each version.

**Verification.** The same rendering bench (`tools/native/rentest.c`) draws the same scene on each backend: clears,
texture formats, blending, lighting, fog, depth, faces. On a PS Vita 2000, the picture matches the macOS reference:
**1.1 levels of average difference**; the remaining differences (edge of an alpha-tested texture, distant ground about
10 levels lighter) are attributed to the hardware. The Vita3K emulator does not allow the picture to be read back (same
section).

One defect appeared only in game: the 2D in pieces (texts reduced to one letter in six). The texture matrix was not
written for already transformed vertices, which read the leftovers of another draw ("The game on Vita").

**Transparency in 16 bits.** The transparent textures of `tex16.cnt` have only 16 alpha levels: the edges of the mist
sprites were visible. With `TexturesAlpha32` (1 by default on Vita, 0 elsewhere), a texture whose image in `tex32.cnt`
has at least 10% of semi-transparent pixels is taken from that archive: 370 of the 843 textures of this format. In
Swamp_60, video memory goes from 22 to 28.5 MB out of 64, measured under Vita3K
("Effect passes and Xbox glow").

### The render thread

On the Vita, the game used only one core out of three, and translating about 270 draws per frame cost about 22 µs each.
`port/render/common/r3_render_mt.c` sits in front of the backend, which does not change: the game records its calls in
a command buffer, which another thread executes while the game prepares the next frame (one frame ahead at most).
Everything the game may rewrite in the meantime is copied; `R3REN_Finish` waits for the draws to end before freeing
memory they read (`docs/en/portage_natif.md`, "render thread"). It is built only for the Vita; `R3_RENDER_MT=0` returns to
direct calls.

At the Wood_10 bench on the console, the median frame went from 23.13 to 18.81 ms with the render thread, then to
16.4 ms (1,114 frames out of 1,200 under 17.5 ms) after fixes that mostly concern computation and sound (chapters 9 and
11). A regression along the way served as a lesson: the transient copies carried the identifier of their original
buffer and poisoned the backend's cache; they now go out without an identifier.

### Wide screen

The 3D was already right: `GLI_xAdjustCameraToViewport2` keeps the vertical angle and widens the horizontal one beyond
4:3. The 2D and the overlaid objects, on the other hand, are placed in proportion to the screen and were stretched by
33% in 16:9. During the pass that draws them (`fn_vDisplayFix`), the fake Direct3D sets a horizontal scale applied at
the end of the vertex shader: together they keep their 4:3 composition, centered, and are clipped to that band; a flat
fill across the full width (fade, cinema bars) stays full width, and the menus have black bars. `Stretch2D=1` restores
the original stretching (`docs/en/portage_natif.md`, "Widescreen").

### Rendering memory

Footprint in Wood_10, 1024 × 768: **446 → 245 MB** (`docs/en/portage_natif.md`, "Memory"). On the rendering side:

* the rings were reserved in advance at 176 MB in all, entirely resident; measured at their peak over eleven levels,
  they serve 3.2 MB of vertices, 0.2 of indices, 0.8 of constants and 7 MB of staging. They are reduced to 8, 1, 2 and
  8 MB per frame in flight, **grown on demand** (previously, a full ring silently lost the draw). Verified by starting
  from 64 KB: 26 growths in Wood_10, complete picture. On 2026-12-13, they start from half of that (4, 0.5, 1 and
  4 MB): GPU buffers 38 → 19 MB ("Memory, second pass");
* MoltenVK's Metal argument buffers are disabled when rendering starts on Apple, without overwriting a value set by the
  user: −45 MB, and slightly faster rendering (Wood_10 in 1024 × 768: 1,272 → 1,614 fps);
* GPU share in Wood_10: 135 MB, of which 37.5 MB of images and about 51 MB internal to the Metal driver and MoltenVK;
  in 4K, the back buffer and the depth add about 70 MB;
* at each load, the GPU's private memory rises by about 45 MB for 1 to 2 s then falls back: internal to the Metal
  driver, "to be looked at again on another backend";
* on Vita, rendering reserves 64 MB of video memory (`docs/en/pack_vita.md`, "Constraints of the console").

### Decompilation errors found in the picture

Besides those of chapters 5 and 6 (mirror, draw mask):

* `GLI_xCreateMaterial` wrote the diffuse color into G, B, A instead of R, G, B; four Direct3D buffer creations had the
  "hardware transformation" test inverted (`docs/en/decompilation.md`, 2026-12-08, `snap_v6` captures);
* `GLI_DRV_vComputeFogEffect` and `GLI_vFogOff` took parameter pointers for versions;
  `GLI_vDoMaterialSelectionForSpriteGenerator` had the transparent color bit inverted (`docs/en/decompilation.md`,
  2026-12-04).

Bugs of the original in the GLI (`docs/en/bugs_originaux.md` §1): the green mask of the R5G6B5 format is 0xF7E0 instead of
0x07E0 (`GLI_fn_vGetSurfacePixelFormat`); the precomputed size of a texture divides the height according to a test on
the width; `VIG_fn_vSetPointToMemoryBuffer` reads and writes shifted bytes. The display drivers that have no effect on
Mac always return "success" (§4).

### The Xbox effects, as options

The 2003 Xbox version had effects that the PC and the Mac do not have. `docs/en/xbox_rendu.md` describes them from its
executable and from GPU traces in the xemu emulator; the port redoes them with its own code, **off by default** unless a
pack turns them on (`docs/en/portage_natif.md`, "Effect passes and Xbox glow"; settings in chapter 10):

| setting | effect | what the source says about it |
|---|---|---|
| `XboxGrading` | baked lighting more saturated and less contrasted, then tinted level by level | curves read from the Xbox `.spc` files, one per level; "not yet compared with an Xbox capture" (`docs/en/shaders_hd.md` §6) |
| `XboxGlow` | halo that shimmers around lums, flames… | textures named in the `.spc`; sources drawn together into a separate image, blurred, added; to be compared with a capture |
| `XboxMirrorBlur` | reflections rendered separately then copied back slightly blurred | color correction constants not read: neutral |
| `XboxScreenFx` | desaturated edges when cages are freed, instead of the blue overlay of the PC and the Mac | a single script effect type connected (5013) |
| `XboxLensDrops` | drops on the lens in the rain | code present but **turned off** in the Xbox version as sold: "outside fidelity" (`docs/en/xbox_rendu.md` §4.2) |

These passes (`port/render/common/r3_fx.c`) are written on the rendering interface alone, so for all backends, and run
before the 2D: the interface is not touched.

**Replacement textures.** A pack (`docs/en/packs.md`) can contain larger images, with the same drawing and the same
proportions. They replace the texture at the moment of upload to the driver; the engine keeps the original sizes in its
structures, so coordinates and sprites do not move (setting `TexturePack`; `docs/en/portage_natif.md`,
"Replacement textures from packs").

### The HD version, for later

`docs/en/shaders_hd.md` studies the 130 shader files of the PS3 demo, **without copying a single line of them**. The PC and
the Mac use none of them. The document proposes, for a future "remaster mode": anti-aliasing (SMAA, FXAA or MSAA in
place of MLAA), dynamic cascaded shadows (4 slices on Xbox, one on PS3: `docs/en/hd_xbox360.md`), halo, soft particles,
image corrections, anisotropic filtering, free internal resolution. The HD textures used by the levels are identical
between Xbox and PS3, apart from the 16-bit word swap (`docs/en/hd_xbox360.md`). None of this is done, except the textures
(through the packs) and one halo, that of the 2003 Xbox; the proposed order for the rest is in
`docs/en/plan_ameliorations.md` §6.

## Where it lives

| | |
|---|---|
| the GLI | `src/gli/` (`gli.c`, `gli_dx8.c`, `gli_dx8.h`, `gli_2d.c`, `gli_fog.c`, `gli_tex.c`, `gli_shadowvol_v9.c`, `sky_v8.c`, `spritegen_v13.c`, `gli_v7.c` to `gli_v14.c`) |
| the neighboring modules | `src/gld/`, `src/tex/`, `src/geo/`, `src/vig/`, `src/hea/`, `src/wat/`, `src/shw/`, `src/pic/`, `src/lum/` |
| the fake Direct3D | `port/glue/d3d8.c` |
| the interface and the backends | `port/render/r3_render.h`, `port/render/null/`, `port/render/vulkan/` (`r3_render_vulkan.c`, `r3_fixed.vert`, `r3_fixed.frag`, `r3_fixed.glsl`, `build.sh`), `port/render/gxm/` (`r3_render_gxm.c`, `r3_gxm_shaders.c`) |
| the common parts | `port/render/common/` (`r3_render_mt.c`, `r3_fx.c`, `r3_png.c`) |
| the optional effects and textures | `port/glue/r3_xbox_grading.c`, `port/glue/r3_texpack.c`, `src/sct/sct_mirror.c`, `src/gli/gli_tex.c` |
| the rendering bench | `tools/native/rentest.c`, `build_rentest.sh`, `build_rentest_vita.sh` |
| the variables | `R3_RENDER_STATS`, `R3_D3D_STATS`, `R3_RENDER_CAPTURE`, `R3_D3D_TEXDUMP`, `R3_CAPS_PC`, `R3_VK_VALIDATION`, `R3_VK_NOVSYNC`, `R3_VK_NOSPEC`, `R3_VK_NOLOADCLEAR`, `R3_D3D_KEEPTEX`, `R3_RENDER_MT`, `R3_GXM_TIMING`, `R3_FRAME_SPIKES`, `R3_TEXPACK_TRACE`, `R3_XBOX_…_TRACE`, `R3_PROBE_*` probes |
| the findings | `docs/en/portage_natif.md` ("Port layer", "First games played", "Performance, high resolution and risks for the rest of the game", "Memory", "Widescreen", "GXM rendering for the Vita", "render thread", "Effect passes and Xbox glow"), `docs/en/shaders_hd.md`, `docs/en/hd_xbox360.md`, `docs/en/xbox_rendu.md`, `docs/en/packs.md`, `docs/en/bugs_originaux.md` §5 |

## What is not established

* **No picture comparison covers a level in game.** The only differences measured against the original are those of the
  title screen (4.8/255) and the main menu (2.6/255). The GXM backend is compared only with the macOS rendering, on a
  test scene.
* **The Xbox effects** have not been compared with a capture from the console; still to be read are the correction
  constants of the reflections, the second screen effect and the character shaders (`docs/en/xbox_rendu.md` §7).
* **The first-play stutter on Vita**, while the shader cache fills up (about 0.3 s per shader on the console): a warm-up
  is "to be planned" (`docs/en/portage_natif.md`, "GXM rendering for the Vita").
* **The tint of the stones in Intro_10**: the normal matrix was its "first suspect"; no source read says whether the fix
  was enough. `docs/en/shaders_hd.md` keeps other leads open (16-bit textures, light map, highlighting table).
* **Two observed differences are not fixed** in the sources read: the default normal of a vertex that has none (0, 0, 1)
  instead of a null normal (É2, "limited effect"), and light indices beyond 8 ignored (É3, "no effect, to keep in
  mind").
* **The 3D background of the title screen** is darker than the reference (precomputed vertex colors, "to be studied on
  the data side").
* **The GPU memory peak at loading** is internal to the Metal driver; it has not been explained.
* **The measurements of 2026-12-12** were made on a loaded machine: they are ratios, not absolute values.
