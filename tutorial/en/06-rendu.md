# Lesson 6 — Rendering: the Direct3D 8 glue and the pixel shader

*[Version française](../06-rendu.md)*

## Goal

Follow a draw of the game from its Direct3D 8 call to the Vulkan pixel shader, read the listing of the states the game
requests, find in it the stage that applies the light map, break it, and measure the effect on a captured frame, taking
into account what varies from one launch to the next.

## Read

* `docs/en/portage_natif.md`, the **Rendering** entry of the section "Port layer": the interface, the two
  backends, the `R3_*` rendering variables, and the paragraph "The menu trace" (what the game really requests).
* `port/render/r3_render.h`: the list of the `R3REN_…` functions (about fifty useful lines).
* `port/glue/d3d8.c`: `r3d_vSubmit` (a draw of the game becomes an `R3REN_Submit`), then the block
  `if (r3d_bStatsOn())` that produces the `ds:` lines of the listing, then `r3d_vCapture`.
* `port/render/vulkan/r3_fixed.frag` in full (190 lines): `op`, `arg`, `main`.
* `port/render/vulkan/r3_render_vulkan.c`: `r3v_vFragSpec`, only to see where the `SC_…` constants come from.

## The path of a draw

1. The engine (`src/gli/`) calls Direct3D 8 through **method tables**, as with COM: `SetTextureStageState`,
   `SetRenderState`, `DrawIndexedPrimitive`… On Mac, this was IndirectX, the original port's imitation of DirectX 8.
2. `port/glue/d3d8.c` provides these tables (`src/gli/gli_dx8.h`). It keeps the states, converts the textures (including
   the Mac byte order), and at each draw builds a compact state `R3REN_State` then calls `R3REN_Submit`.
3. The `vulkan` backend chooses (or creates) a **pipeline** for this state key, and draws with an "uber" shader that
   emulates the fixed pipeline of Direct3D: `r3_fixed.vert` (transforms, lighting, fog) and `r3_fixed.frag` (texture
   stages, specular, fog, alpha test).

In `r3_fixed.frag`, each stage combines two arguments with a `D3DTOP_…` operation: this is `op()`, a `switch` on the
operation number. Since commit `cd3b67b`, the configuration of the stages is a **specialization constant** of the pipeline
(`SC_C0`…, filled in by `r3v_vFragSpec`): the shader compiler keeps only the useful path. `R3_VK_NOSPEC=1` goes back to
reading per pixel, for comparison.

## Run

The listing of the game's calls, `R3_D3D_STATS=1`, is written at frames 60, 600, 3000 then every 3000:

```
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 45 $T/l06.log R3_D3D_STATS=1
sed -n '/dump at frame 600/,$p' $T/l06.log | grep 'ds:stage1'
```

```
[d3d] ds:stage1               2        513 0x01000201  x1696
[d3d] ds:stage1               5        513 0x01000201  x71446
[d3d] ds:stage1               5     131333 0x01020102  x47192
[d3d] ds:stage1             274        513 0x01000201  x2883
[d3d] ds:stage1             324        513 0x01000201  x120009
[d3d] ds:stage1             324      66049 0x01010201  x23
[d3d] ds:stage1             850        513 0x01000201  x4
[d3d] ds:stage1             850      66049 0x01010201  x4
[d3d] ds:stage1             850     131333 0x01020102  x8846
```

Each line is a distinct state of **stage 1** (the second texture stage) and the number of draws that used it up to
frame 600. The first number identifies the vertex format (324 = 0x144, the format of the 2D draws; 850 = 0x352…). The
second is the color operation and its arguments, packed as `op | arg1 << 8 | arg2 << 16` (the `r3d_bStatsOn` block of
`d3d8.c`):

* 513 = 0x000201: operation 1, **`D3DTOP_DISABLE`**: no stage 1, the common case;
* 131333 = 0x020105: operation **5, `MODULATE2X`**, argument 1 = 1 (`D3DTA_CURRENT`, the result of stage 0),
  argument 2 = 2 (`D3DTA_TEXTURE`, the texture of stage 1).

`MODULATE2X` on stage 1 is the **light map** of the scenery: the color of the base texture, multiplied by the baked
lighting, multiplied by two (to be able to brighten as well as darken). `docs/en/portage_natif.md` notes it in the menu
listing: "MODULATE2X (stage 1, light map)". 47,192 + 8,846 draws in 600 frames: the title screen is made of it.

## Change

In `port/render/vulkan/r3_fixed.frag`, function `op`, remove the factor 2:

```
    case 5: return a1 * a2;                                    // MODULATE2X
```

instead of `return a1 * a2 * 2.0;`. The shaders are compiled by `glslc` during `build.sh`
(`port/render/vulkan/build.sh`, output in `$T/build/gen/`): rebuild.

```
tools/native/build.sh $T/build
```

## Verify

Capture frame 600 of the game (the title screen), movies skipped. **The capture folder must exist**: otherwise, nothing
is written and nothing says so (lesson 10).

```
mkdir -p $T/cap_mut
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/l06m.log \
    R3_NO_VIDEO=1 R3_RENDER_CAPTURE=600 R3_RENDER_CAPTURE_DIR=$T/cap_mut
grep captured $T/l06m.log
```

```
[d3d] frame 600 captured: /tmp/r3tuto/cap_mut/image_00600.png
```

You need a reference image taken in the same way, therefore **with the original shader**. Make it after the rollback
("Undo" part) in `$T/cap_ref`, then compare with this small script, `$T/imgdiff.py`:

```python
import sys
from PIL import Image, ImageChops, ImageStat
a = Image.open(sys.argv[1]).convert("RGB"); b = Image.open(sys.argv[2]).convert("RGB")
d = ImageChops.difference(a, b)
print("écart moyen par canal : %.1f / 255" % (sum(ImageStat.Stat(d).mean) / 3))
print("luminosité moyenne : %.1f -> %.1f" % (sum(ImageStat.Stat(a).mean) / 3, sum(ImageStat.Stat(b).mean) / 3))
```

```
python3 $T/imgdiff.py $T/cap_ref/image_00600.png $T/cap_mut/image_00600.png
```

```
écart moyen par canal : 21.7 / 255
luminosité moyenne : 47.7 -> 35.7
```

(Mean difference per channel, mean brightness.) The image is clearly darker: a quarter less brightness. But before
concluding, you need to know what the difference is worth **between two identical launches**. Two references taken with
the original shader (one with movies, the other without):

```
écart moyen par canal : 7.2 / 255
luminosité moyenne : 47.4 -> 47.7
```

Two "identical" images already differ by 7 out of 255 on average. If you open the two PNGs, you see why: the camera of the
title screen follows a path through the scenery, and it advances **with real time**, not with the frame number. Frame 600
is not taken at the same place on the path from one launch to the next. The pixel-by-pixel difference therefore mixes your
change and the camera movement; the **mean brightness**, on the other hand, barely moves between two references (47.4 and
47.7) and drops clearly with the change (35.7). Always choose a measurement that launch noise does not dominate, and
measure that noise first.

For a pixel-exact comparison, you need a fixed scene: a 2D menu (lesson 8), or an imposed position (`R3_TELEPORT`,
`R3_DEBUG_TP`, `port/glue/r3_teleport.c` and `r3_hudtrace.c`).

## Undo

```
git checkout -- port/render/vulkan/r3_fixed.frag
git status --short
tools/native/build.sh $T/build
mkdir -p $T/cap_ref
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/l06r.log \
    R3_NO_VIDEO=1 R3_RENDER_CAPTURE=600 R3_RENDER_CAPTURE_DIR=$T/cap_ref
```

This last launch serves twice: it is the reference for the comparison, and the proof that the executable has the original
shader again. The PNGs stay in `$T`: they are images of the game, they never enter the repository.
