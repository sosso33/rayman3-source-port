<h1 class="part" id="partie-iii">Part III — Images, sounds and movies</h1>

# 8. The original image: from GLI to Direct3D 8

## Three levels

The engine never speaks directly to the graphics card. Between its objects and the pixels, there are three levels:

```text
  world objects (superobjects, geometry, materials, lights)
        |
        v
  GLI   the engine's display driver: visibility, lighting, materials, textures, effects
  GLD   the devices and the render windows ("viewports")
        |
        v
  Direct3D 8, fixed pipeline    (on PC: the real one; on Mac: IndirectX, which translates it to fixed OpenGL)
```

The `GLI` code that was rewritten is that of the DirectX 8 version of the driver. On the Mac, it calls the method
tables of Direct3D exactly as on PC; it is IndirectX, underneath, that translates to OpenGL. The project
drew a fidelity rule from this, written in `docs/en/shaders_hd.md`: **the reference is Direct3D 8 in fixed pipeline**,
not the Xbox or HD versions of the game, which had their own shaders.

> **Coming from OpenGL:** if you knew OpenGL before shaders, you know this world: `glLight`,
> `glMaterial`, `glFog`, and texture stages combined by `glTexEnv`. Direct3D 8 in fixed pipeline is the
> same thing with other names: *render states*, *texture stage states*, a light structure and a
> material structure. No shader is written by the game.

## What the game really asks for

Before writing the port's rendering, the project made a **survey**: it ran the native game on the menu
for 600 frames with a Direct3D emulation that counts everything, then on eleven levels. The result is
reassuringly modest.

- **Draws**: almost only indexed primitives, in triangle lists and strips; a few
  draws from memory for 2D.
- **Vertex formats**: a 2D format already transformed (screen position, color, one texture
  coordinate: about two hundred draws per frame in the menu), a few 3D formats, a format without color for the
  shadow volumes, and a two-stream declaration (position, normal and three sets of coordinates in one, the
  color in the other).
- **Textures**: 24 and 32 bits, from 128 to 512 pixels per side, with several reduction levels (mipmaps).
- **Blending**: opaque, classic transparency, multiplication by the destination color, addition.
- **Depth**: "less than or equal", "equal" and "always".
- **The stencil**: increment and decrement, for the shadows.
- **Texture stages**: at most a few operations, always the same. The game code sets only
  constants, `DISABLE`, `SELECTARG1` and `SELECTARG2`, `MODULATE`, `MODULATE2X`, `ADD` and `BLENDCURRENTALPHA`.
  The more exotic operations of Direct3D 8 (bump mapping, premodulation) are **never** requested.
- **Fog**: linear, computed per vertex.
- **Lighting**: few lights (only one, directional, in the menu), never more than eight at a time.

This survey set the specification for the port's rendering (chapter 9): we do not emulate all of Direct3D 8, we emulate
**what this game uses of it**, and we can prove it.

## Light: mostly baked

The scenery of Rayman 3 is lit **in advance**. Each vertex carries a color computed outside the game (the code
calls it "RLI"; the `ISI` module manages them, one table per level of detail), and part of the scenery also receives
a **lightmap**, applied on the second texture stage with the `MODULATE2X` operation.
The engine even contains, in the `RAY` module, the calculation of this precomputed radiosity; the in-game captures
never saw it called.

Dynamic lights are added on top, and the way GLI sets up Direct3D depends on the object:

| Case | Where the color comes from | The lights |
|---|---|---|
| scenery with baked colors | diffuse and ambient = vertex color | diffuse divided by two |
| object without baked colors | everything comes from the material | diffuse divided by two |
| character | like an object without baked colors | divided by two, point lights ignored |
| world sprite | lighting off | — |

Why divide the lights by two? Because the final image goes through a `MODULATE2X`, which multiplies by
two. The study of the shaders of the Xbox and HD version showed that these versions do the same thing differently: **both
families share the same color scale**. For an object without baked colors, the Direct3D
formula and the Xbox one are even identical term by term.

One detail of GLI mattered a lot for the port. When an object is enlarged, its normals (transformed as
Direct3D does, by the inverse transpose of the matrix) get shorter, and the lighting drops. GLI compensates: it
**multiplies the color of the lights by the maximum scale** of the object's matrix. The next chapter tells
what happens when you forget the inverse transpose and keep the compensation.

## Fog

Fog is **linear, per vertex**. The start of the fog is extrapolated so that the density is zero at
the camera, and the fog color is **halved for the characters**. These two behaviors
seem arbitrary; they are those of the original, and the port keeps them.

## Several passes over the same geometry

Some surfaces are drawn **several times**: one pass for the texture, another for the next stage,
one for the lightmap, sometimes a second mesh, each time with a depth test of "less than or equal" or
"equal". The technique assumes that each pass produces **exactly** the same depth for the same vertex.
That was true for the fixed pipeline of 2003; it is not necessarily so for a shader compiler of 2026
(chapter 9).

## Mirrors and water

The platforms of Intro_15 are surrounded by water that reflects the sky. This water is a **mirror**: when a
surface of this kind is visible, the engine computes a camera symmetrical with respect to its plane, and sends the scene
a second time, seen from that camera.

Two tests decide what goes into the reflection. First, the engine projects the mirror's bounding box onto the
screen, and draws the reflection only if this box is not empty. Then, each module of an object carries a
mask of draw modes; depending on one bit of the view's mask, the engine keeps one or the other of two modes, and the
reflection is sent with this bit removed. Two decompilation errors, one in each test,
turned the water of Intro_15 into a black puddle, then into dark purple water that reflected only the particles;
one of them also made duplicate surfaces flicker on the pillars of the door. Both were
corrected, and verified against the original on the five functions that do this mask test.

## Shadows

The characters' shadows are **geometry**: the `SHW` module draws shadow objects under the
characters, and the game also uses **shadow volumes** marked in the stencil (increment, decrement), with their
own vertex buffers. Nothing is computed with a shadow map, unlike the HD version, which adds
cascaded dynamic shadows (chapter 13).

## The water and heat effects, and IndirectX's capabilities

The driver contains two more ambitious effects: `WAT`, an animated wave texture for the water, and `HEA`, a
distortion of the image by heat. They ask Direct3D for particular texture operations, and the game
first queries the **capabilities** of the device. On the Mac, IndirectX does not report them all: the snapshots
of the original show that both effects are **disabled** in the Mac version, and that the ripples in the water and
the light reflections do not appear there.

The port reproduces IndirectX's capabilities, to stay faithful to the Mac. A variable (`R3_CAPS_PC=1`) gives the
game the capabilities of a PC, which turns these effects back on.

## What IndirectX left in the code

The GLI of the Mac version calls Direct3D 8 **as IndirectX translated it**, with two differences that a real
Direct3D would not reproduce, and that `docs/en/bugs_originaux.md` lists:

- a draw from memory with a **stride of 0** between the vertices: IndirectX takes the size of the current vertex
  format, whereas Direct3D would repeat the first vertex (and the copy quad would be invisible);
- the 32-bit images passed to the function that fills a surface are stored **in PowerPC words** (bytes
  A, R, G, B), whereas Direct3D expects little-endian words.

The 24-bit images have their own trap. The Mac's GF image loader stores the planes of the file in reverse
within each pixel, and IndirectX read the result as a big-endian word. The port had ignored this at first:
in the first sessions played, the forest was bluish and the red lums were blue, because red and
blue were exchanged in most of the textures of the scenery and the characters. The Ubisoft logo and the
loading screens, for their part, turned yellow, for a related reason.

> **Coming from Vulkan:** these are exactly the format problems you meet when writing a texture
> loader: `B8G8R8A8` versus `R8G8B8A8`, words versus bytes. Here, the difficulty is that you have to reproduce not
> the format of the file, but the way a translation layer from 2003 interpreted it.

## And the 2D

The menus, the texts, the health bars, the sprites and the screen effects go through the same driver, with
vertices already transformed into screen coordinates. The sprite generator is an impressive function: it
reserves more than 400 KB of local variables on the stack, which forced on the port a minimum stack of 8 MB for
all its threads (chapter 12).

## What to remember

- GLI programs Direct3D 8 in fixed pipeline; this is the fidelity reference, even on the Mac.
- The game uses only a small part of Direct3D 8, and a survey makes it possible to prove it.
- The scenery is lit in advance (per-vertex colors, lightmaps); the dynamic lights are
  divided by two then doubled by `MODULATE2X`.
- Mirrors, multiple passes and shadow volumes rely on the depth and the stencil, and require an
  exactly reproducible depth.
- The Mac version has its peculiarities (IndirectX's capabilities, byte order of the images), and the port keeps them.
