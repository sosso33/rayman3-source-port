# 9. The port's picture: Direct3D 8 emulated, rendered by Vulkan

## Keep the game's code, replace what lies beneath

The `GLI` code of chapter 8 is reference code: verified at the bench, it calls the Direct3D 8 method tables at the
exact places where the original called them. The port does not touch it. It gives it a **fake Direct3D 8**, and
translates what it receives to a rendering interface of its own, behind which a **backend** talks to a real graphics
API.

```text
  src/gli (game code, unchanged)
      |  Direct3D 8 calls through the method tables
      v
  port/glue/d3d8.c          fake Direct3D 8: resources in memory, device state
      |  compact state + draw
      v
  port/render/r3_render.h   the port's rendering interface
      |
      +--> vulkan/   Vulkan 1.1 (MoltenVK on macOS): one uber-shader, one pipeline cache
      +--> null/     draws nothing, counts the calls
```

**The fake Direct3D** (`port/glue/d3d8.c`) keeps the resources (textures, surfaces, vertex and index buffers) in
ordinary memory: when the game "locks" a texture, it receives a real pointer and writes into it. It also holds the
device state: *render states*, texture stage states, matrices, lights, material. At each draw, it builds a **compact
state** and sends it, with the vertices, to the rendering interface. Modified texture levels are converted to
`B8G8R8A8` and sent at the first draw that uses them.

**The rendering interface** (`port/render/r3_render.h`) was redesigned on 10 December from the listing of chapter 8.
It keeps Direct3D's conventions, so that the translation stays mechanical: "row vector" matrices, `0xAARRGGBB`
colors, Direct3D 8 enumerations with their SDK values, pixel centers at integer coordinates. The compact state fits
in one structure: blending, depth, culling, stencil, alpha test, fog, lighting, and four texture stages with their
samplers.

> **Coming from OpenGL:** this is the approach of translation layers such as those that run old Direct3D games on
> Vulkan: you do not need to understand the game, only the API it calls. The difference is that here the API to
> emulate is reduced to what the listing showed, which makes the work finite and verifiable.

## One uber-shader for the fixed pipeline

Vulkan has no fixed pipeline. The backend (`port/render/vulkan/`) emulates it with **a single pair of shaders**,
`r3_fixed.vert` and `r3_fixed.frag`, which receives for each draw a block of constants describing the fixed state:

- the vertex shader reproduces the transformation and the lighting formula of Direct3D 8: material color sources,
  per-light ambient, range, attenuation, spotlight cone, clamping, linear fog per vertex or by table, generated
  texture coordinates (for chrome);
- the pixel shader executes the texture stages (`MODULATE`, clamped `MODULATE2X`, `SELECTARG`, `ADD`…), the specular,
  the fog and the alpha test.

What cannot be a constant (blending, depth, stencil, faces, vertex layout, primitive) selects a Vulkan **pipeline**,
kept in a cache by key. Vertices, indices and constant blocks go into **ring buffers**, one set per frame in flight
(two frames in flight). The game draws into an offscreen back buffer, at its own resolution; at presentation, that
buffer is copied with scaling into the swapchain.

Without a window, the backend draws offscreen and can write PNG captures (`R3_RENDER_CAPTURE`), which makes it
possible to compare a frame of the port with a capture of the original automatically. The first try, on the main
menu, gave a mean difference of 2.6 out of 255 from the original's picture in rppc; 4.8 on the title screen, whose 3D
background then came out a little darker than the reference.

## Three fidelity gaps, and their lesson

### Normals

The first serious gap was found **by reading the shaders of the HD version**, not by playing. The vertex shader
transformed normals by the world-view matrix. Direct3D 8, like fixed OpenGL, transforms them by the **inverse
transpose** of that matrix, and the game turns renormalization off. For an object scaled up by a factor s, the
original normal therefore has a length of 1/s, and the port's a length of s. Add the GLI's compensation, which
multiplies the lights by s (chapter 8): the port's diffuse lighting was wrong by a factor of **s²**. A rock scaled up
twice was lit four times too strongly; a colored light saturated on it instead of tinting the precomputed colors. It
was the prime suspect for the bluish tint of the stones in Intro_10.

The fix computes the normal matrix on the processor, at each draw, and passes it to the shader. A second, smaller gap
followed: a vertex without a normal must have a **zero** normal (only ambient and emissive count), not (0, 0, 1).

### Multiple passes

On the pillars of the gate in Intro_15, whole triangles flipped from one frame to the next. The game redraws the same
geometry in several passes, with a "less or equal" or "equal" depth test (chapter 8). Under MoltenVK, the vertex
shader, compiled separately for each pipeline with fast-math optimizations, did not always produce **exactly** the
same depth from one pass to the next. A single word was enough: `invariant gl_Position`, which forces the compiler to
compute the position the same way in all shaders. Thin streaks remain where the data has distinct, nearly coplanar
faces.

> **Coming from Vulkan:** `invariant` is a qualifier that is easily forgotten, because it only serves techniques with
> several passes over the same geometry. The engines of 2003 lived on them; as soon as you emulate them with distinct
> pipelines, it becomes indispensable.

### Orientation

The move from Direct3D's conventions to Vulkan's was verified, camera orientation included: no flip was needed.

## Performance

### Measuring

The port has a performance bench of its own. `R3_RENDER_STATS=1` gives the frames per second, the backend's time, and
the **GPU duration** of each frame, measured by two Vulkan timestamps. A variable (`R3_REFRESH_HZ`) changes the
refresh rate announced to the game, which makes it possible to lift the game's own limiters in order to measure.

The first series of measurements, on 11 December, on an entry-level MacBook Air M3, gave a clear result: **4K holds
60 frames per second**, only just in the heaviest level when the machine heats up. About 380 draws per frame, 30 to
60 pipelines, a single render pass. Above all, **the whole cost is on the GPU**, and it follows the number of pixels;
the processor (the engine and the Direct3D translation) stays under 1.3 ms per frame.

### `discard`, on a tile-based GPU

Why was the GPU struggling? Because the only pixel shader contained the **alpha test's `discard`**, for all draws. On
a tile-based GPU (Apple's, and most mobile GPUs), a shader that can reject a pixel prevents hidden surface removal:
each overlapping layer is computed in full. A trial without `discard` (wrong, since it breaks the alpha test) divided
the GPU time by nearly three in a forest level.

The first fix compiles **two variants** of the pixel shader from the same source, with and without `discard`. The
pipeline key takes the variant with `discard` only when the alpha test is active with a function other than "always";
otherwise the test never rejects anything, and the picture is unchanged **by construction**. The GPU time of the
forest level in 4K was halved.

### Specialization

The second fix went further. Interpreting the four texture stages at every pixel, from a block of constants, is
expensive: a trial with a shader reduced to "texture × color" (wrong, too) showed that this was most of the remaining
cost. Vulkan offers a clean solution: **specialization constants**. The operations and arguments of the stages, the
specular and the fog become constants fixed when the pipeline is created, and enter its key. The compiler keeps only
the useful path.

The verification followed the project's method: a temporary trial decoded the constants as the shader does and
compared them with the block at each draw, on seven levels and the menu, without a single difference over hundreds of
thousands of draws; then captures. Measured in 4K, alternating the two versions on a loaded machine, the GPU time of
the forest level goes from 14 to 2.1 ms. The number of pipelines increases (from 44 to 65 in this level), but their
total creation time does not change: a specialized shader compiles faster.

> **Coming from Unity:** this is the principle of shader variants and keywords (`multi_compile`): a single source,
> compiled into as many versions as there are combinations in use. Vulkan does it without a preprocessor, when the
> pipeline is created, and only for the combinations the game really asks for.

### Clearing

A last, more modest gain: the game clears its target once per frame. MoltenVK translates the explicit clear into a
full-screen draw; the backend recognizes a clear of the whole target before any draw, and has it done at the opening
of the render pass (`loadOp` set to CLEAR). The next step, not writing depth to memory at the end of the pass, is
**not** done, and `docs/en/portage_natif.md` says why: the pass does not know, when it opens, whether it will be the last
of the frame on that target (a mirror or a texture render target can cut it and reopen it).

## Memory

At the start, the port took about 450 MB in a forest level, for a game designed for 128 to 256 MB. The breakdown
pointed out the culprits:

- the **ring buffers** of the renderer, reserved in advance at generous sizes (176 MB in all), while the highest need
  measured over eleven levels was much smaller. They are now sized to the need and **grown on demand**; before, a full
  buffer silently lost a draw;
- MoltenVK's **Metal argument buffers**, disabled at startup on Apple: 45 MB less, and slightly faster rendering;
- the **texture copies** in the fake Direct3D, freed as soon as the texture is sent to the GPU (the game always
  rewrites a whole level; a read-back would be reported, and has never been seen).

Result: about 245 MB in the same level. A peak internal to the Metal driver, at each load, remains unexplained; it is
specific to macOS and will have to be looked at again on another backend.

## The window and full screen

The game always renders at **its** resolution, the one chosen in its menu. The port's full screen is the desktop's,
without a display mode change: the picture is scaled at presentation, proportions kept, with black bars. The host
layer holds a "logical size" that the game sees, and converts the mouse. A window larger than the screen (a resolution
in Retina screen pixels, for example) is shrunk instead of being cut off.

## What to remember

- The game's rendering code stays intact; a fake Direct3D 8 translates it to a rendering interface of its own.
- An uber-shader emulates the fixed pipeline; the non-programmable states select a pipeline kept in a cache.
- Fidelity hangs on details: the inverse transpose for normals, `invariant gl_Position`.
- On a tile-based GPU, `discard` and the interpretation of the stages cost the most; two variants, then
  specialization, divide the GPU time without changing the picture.
- Memory is measured and broken down before it is optimized.
