# Shaders of Rayman 3 HD (PS3): what they teach us for our rendering

*[Version française](../shaders_hd.md)*

Study (read-only) of the `USRDIR/psm/` folder of Rayman 3 HD (PS3 demo, NPUB30714), compared with our Vulkan rendering
(`port/render/vulkan/r3_fixed.*`, `port/glue/d3d8.c`) and with what the Mac's GLI sends to Direct3D 8 (`src/gli/`).

**Ownership**: these shaders are under Ubisoft copyright. Nothing of them is copied here or elsewhere in the repository; this
document describes in our own words the algorithms, the formulas and the organization of the constants, and quotes only
names of files, constants and registers.

## 1. Inventory

130 files: 79 `.psh`, 28 `.vsh`, 9 `.vc`, 5 `.h`, 4 `.hlsl`, 1 `.cg`, and 4 compiled caches
(`pixelShaderCache_ps3.bin`, `…_xenon.bin`, `vertexShaderCache_ps3.bin`, `…_xenon.bin`). `jconfig.vc` is not a
shader: it is the `jconfig.h` of libjpeg for Visual C++, stray there.

### Origin: how to sort them

Almost all the files of the 2002 game have kept, at the top or in a comment, their **Xbox assembly** version
(`ps.1.1` / `xps.1.1` with the Xbox-specific instructions `xmma`, `xdm`, `xdd`, `mul_x2`, co-issued `+`; on the
vertex side `vs.1.1`/`xvs.1.1`, registers `c-96…c-41`, `#pragma screenspace`). The HD team added under this comment
an HLSL translation (registers `c0…`, outputs `TEXCOORD5` for the color, fog computed in `uv.z`, `.gbar` byte
swap of the colors under `#ifdef PS3`). A file **without** Xbox assembly is an HD addition.

| Origin | Files |
|---|---|
| Xbox 2001–2002 (Nicolas Meyer: `lighting`, `skinningdeformation*`, `morphing`, `chrome`, `shadow`, `texture`, `screenspace`, headers `DX8_*`; Daniel Raviart, Dec. 2002: `1t_d_lighting`, `1t_d_8s`, `2t_d_chromeA/B`) | vertices: `1t_d`, `1t_d_nf`, `1t_d_soft`, `1t_d_8s`, `1t_d_lighting`, `1t_d_chrome`, `2t_d`, `2t_d_sppt`, `3t_d_sppt`, `2t_d_chromeA`, `2t_d_chromeB`, `2t_2d`, `basic`, `lighting`, `skinningdeformationlighting`, `morphingskinningdeformationlighting`, `chromeskinningdeformationlighting`, `skinningdeformationshadow`, `Glow`; `.vc` fragments; `.h` headers |
| Xbox, pixels (layer combinations) | `a`, `a_perso`, `a_t`, `avt`, `avt_avt`, `avt_avt_avt`, `avt_cvt`, `C`, `C_AVT`, `c_avt_avt`, `C_aVT_CVT`, `C_cit`, `C_CVT`, `C_CVT_AVT`, `C_CVT_CVT`, `C_CVT_CVT_CVT`, `c_gouraud`, `c_m`, `C_m2x`, `c_mvt`, `c_noov`, `c_nvt`, `C_perso`, `C_perso_am`, `c_sprite`, `C_tVT`, `C_TVT_TVT`, `cvt`, `cvt_avt`, `Cvt_CVT`, `cvt_cvt_avt`, `CVT_CVT_AVT_AVT`, `cvt_tvt`, `cvt_tvt_avt`, `n`, `n_a`, `n_cvt`, `n_perso`, `t`, `t_a`, `t_avt`, `t_cvt`, `T_M2x`, `t_perso`, `tvt_a`, `tvt_aVT`, `tvt_tVT` |
| Xbox, full-screen effects (already in the Xbox game, absent from the PC/Mac) | `Glow`, `AutoGlow`, `AutoGlow0`, `Mirrors`, `blur`, `bw`, `negative`, `grey`, `effect1` (`texbem` bump mapping), `Edge`, `Edge1`, `Edge2`, `__Edge`, `_Edge2` (edge detection) |
| HD (PS3/Xbox 360, 2012) | `MLAA_Edge/Weight/Blend` (+ `.vsh`), `ShadowMap.psh`, `ShadowMap.cg`, `ShadowBlur`, `ShadowBlendScene`, `copy`, `copy_depth`, `copy_quarter_depth`, `copySceneAndDepth`, `redcorrection`, `blendTexs`, `loading` (loading bar, the assembly is only a leftover), `GlowSimple` (+ `.vsh`), `simple` (+ `.vsh`), `basic.psh`, `2dLine` (+ `.vsh`), `sprite2dt4.vsh`, `4t_d_sppt.vsh`, `skinningshadow.vsh`, and the four `.hlsl` files (`skinning`, `morphskinning`, `chromeSkinning`, `skinningshadow`) that combine vertices and pixels |
| Mixed | `c_noov_soft`: Xbox base (texture × color) + HD soft particles (see § 4.1); `1t_d_soft.vsh`: Xbox base + screen position for these particles |

Caches: `MLAA_*` and `ShadowMap.psh` exist only in the **Xenon** (Xbox 360) caches; on PS3 the antialiasing
goes through Sony's SPU MLAA and the shadows through `ShadowMap.cg`.

### Naming convention of the pixel shaders

The legend is written in the comment of `avt_cvt.psh`: each texture **layer** receives a code, the layers
are separated by `_`, from the first (stage 0) to the last. Upper and lower case are equivalent.

| Code | Meaning | Blending of the layer with what precedes |
|---|---|---|
| `C` | *Copy* | opaque color (first layer) |
| `T` | *Transparency* | blending by the texture's alpha |
| `A` | *Additive* | addition (color × texture alpha) |
| `M` | *Mul* | multiplication (`m2x`: × 2) |
| `N` | *Non-zero* alpha test | the texture's alpha is kept for the alpha test |
| `VT` | *Vertex Transparency* | the layer's weight comes from a per-vertex transparency |
| `cit` | copy, alpha = 1 − alpha of the 2nd texture (inverted mask) | |
| `perso` | character: texture × color × 2, texture alpha (`n_perso`: × 1) | |
| `gouraud` | no texture, vertex color alone | |
| `sprite` | sprite: texture color as is, alpha × vertex alpha | |
| `noov` | "no overlight": texture × color, without the × 2 | |
| `am` | (`C_perso_am`) character with alpha mask from the 2nd texture | |

Examples: `C_CVT_AVT` = layer 0 copied, layer 1 copied with per-vertex transparency, layer 2 added with
per-vertex transparency; `tvt_aVT` = layer 0 transparent weighted by the vertices, layer 1 added weighted by
the vertices.

On the vertex side: `Nt_d` = N sets of coordinates, one diffuse color; `nf` = no fog; `soft` = additional screen
position; `8s` = 8 spherical lights; `chromeA/B` = reflection on layer A (stage 0) or B (stage 1); `sppt` = the
**specular** color (`oD1`) carries the transparency weights of each layer (comment "Specular contain
transparency for each texture layer"); `2d` = vertices already in screen space.

### Common formulas of the Xbox combinations

- **Overbright × 2**: almost all the combinations end with `résultat = couches × diffuse × 2`
  (`mul_x2`, `xmma_x2`). The color of vertices and lights is therefore encoded at half intensity (0x80 = neutral), which
  allows overbright up to × 2. Exceptions: `n_perso`, `c_noov`, `C_perso_am`, `avt_avt`, `c_sprite`
  (× 1), `C_m2x` (× 4 in all).
- **Layer weights carried by the specular color** (`*_sppt`, `C_CVT_CVT`, `C_CVT_CVT_CVT`, `C_aVT_CVT`,
  `CVT_CVT_AVT_AVT`, `cvt_cvt_avt`, `cvt_tvt_avt`, `Cvt_CVT`): for each vertex, the CPU computes, from the
  per-vertex transparencies A₁, A₂, A₃ of the layers, the final weights of the cascaded blending, and stores them in
  (r, g, b, a) of the specular, for example for three copied layers
  g = (1 − A₁)(1 − A₂), b = A₁(1 − A₂), a = A₂, then
  `couleur = 2 · diffuse · (t₀·g + t₁·b + t₂·a)`. This is exactly the result of three successive
  "blend by vertex alpha" passes that the PC/Mac does in several draws (`GLI_fn_vPrepareStagePass`,
  `src/gli/gli_v8.c`: opaque pass then `SRCALPHA/INVSRCALPHA` passes), in a single pass.
- **Additive layer** (A, AVT): `résultat += t · t.a · (poids du sommet)`.
- **Transparent layer** (T, TVT): `résultat = lerp(résultat, t, t.a · poids)`.
- **Fog** (HD): `couleur = lerp(couleur_brouillard, couleur, f)` after the × 2, f computed per vertex (§ 2.3).

## 2. Lighting and fog of the original

### 2.1 `lighting.vc` / `lighting.vsh` (dynamically lit objects, characters)

Constants (`DX8_ShaderConstantMapping.h`, the Xbox's negative registers; `DX8_LightingConstantMapping.h` gives the
same layout starting at c40 for Daniel Raviart's shaders; in HD, `lightingInfo[35]` starting at c102
or c40):

| Xbox register | Content |
|---|---|
| c-96, c-95 | screen scale and offset (`screenspace.vc`, Xbox-specific) |
| c-94…c-91 | object → screen matrix, transposed |
| c-90…c-87 | R, G, B, A colors of the **4 directional lights of group 1**, transposed (one component per light) |
| c-86…c-83 | directions of the 4 lights, **in object space**, normalized |
| c-82…c-75 | same for group 2 (lights 5 to 8); formerly "spherical" (commented out) |
| c-74, c-73 | near and far ranges of the spherical lights (unused) |
| c-72…c-59 | "paraspherical" lights (unused, commented out) |
| c-58 | ambient |
| c-57 | diffuse of the material |
| c-56 | "ambient" of the material (in fact an additive, emissive term) |
| c-55…c-52 | UV offset of stages 0 to 3 (texture scrolling) |
| c-41… (×32 ×3) | 32 deformation matrices 3 × 4, interleaved (column 1 at c-41+i, 2 at c-9+i, 3 at c23+i) |

Formula per vertex, N normal in object space, Dᵢ direction of light i (towards where it shines), Cᵢ its
color:

  color = ( Σᵢ₌₁..₈ max(−N·Dᵢ, 0) · Cᵢ + ambient ) × material_diffuse + material_ambient

- only **directional** lights (8 at most, two groups of 4); point lights are converted by the
  CPU into directional lights per object (direction object center → light, attenuated color): this is
  `GLI_vSendObjectToLights` (`src/gli/gli_v11.c`) and the type `GLI_C_lSphericalLightBis`;
- **no vertex color** in this shader; no specular; alpha computed like the colors (A channel
  of the lights);
- no clamping: the `oD0` output is saturated to [0, 1] by the hardware, then × 2 in the pixels (§ 1).
- Lights and normals in object space: **the scale of the object matrix plays no part**.

`1t_d_lighting.vsh` (D. Raviart) is the same formula with the normal renormalized and without the sign change (it expects
directions "towards the light").

### 2.2 `1t_d_8s.vsh` (scenery with baked lighting + dynamic lights)

  color = RLI + Σᵢ₌₁..₈ max(N·Lᵢ, 0) · (Rᵢ − dᵢ)/Rᵢ · [dᵢ < Rᵢ] · Cᵢ

RLI = baked color of the vertex; Lᵢ = normalized direction vertex → light (positions in object space);
dᵢ = distance; Rᵢ = maximum range (`C_DYNLIGHT_SPHERICAL_GROUP*_MAXIMUM_RANGES`, c28 and c48). **Linear**
falloff down to 0 at the range; the lights **are added** to the RLI without being multiplied by it or by a
material. The `C_DYNLIGHT_…_ATTENUATIONS` variants (constant, linear, quadratic) are commented out.

### 2.3 Fog

Always **linear on the view depth** (the w component of the clip position, that is z in camera space):
f = sat((end − w)/(end − start)), then `couleur = lerp(couleur_brouillard, couleur, f)`. On Xbox, `oFog` receives
w directly and the hardware fog table does the rest; in HD, `fogParam` = (active, start, end) in c4.
`1t_d_nf` turns the fog off (sprites, sky).

### 2.4 What the Mac does (fixed-function Direct3D 8) and what our uber-shader does

The PC and the Mac use none of these shaders: the DX8 GLI (`src/gli/`) programs the fixed pipeline of
Direct3D 8 (on Mac through IndirectX, which translated it into fixed-function OpenGL). **The fidelity reference is therefore
fixed-function Direct3D 8**, not the Xbox nor the HD. Summary of what the GLI sends (`GLI_DX8_vUseCurrentLightSet`, `gli_v11.c:904`):

| Case | Material sources | D3DRS_AMBIENT | Material | Lights |
|---|---|---|---|---|
| object with RLI | diffuse and ambient = **vertex color** (COLOR1), emissive = material | ambient of the material = white | diffuse 1, emissive 0 | diffuse × 0.5 (`GLI_C_xCharacterScale`) |
| object without RLI | all from the material | ambient color of the light set | diffuse = diffuse of the material, ambient = diffuse, emissive = "ambient" of the material + offset | diffuse × 0.5 |
| character | same as without RLI | same | diffuse × 0.75 or × 0.5, emissive × 0.5 | × 0.5; point lights ignored; type 8: × 0.25 |
| world sprite / RLI without light | lighting off | | | |

The stage combinations: scenery `MODULATE` (× 1) and light map in `MODULATE2X` on stage 1
(`GLI_DRV_vDoCopyLM0`, `gli_v8.c:1195`); characters `MODULATE2X` (`gli_v7.c:1425`); overbright
`MODULATE2X` (`gli_v7.c:2348`). Lights at half intensity × 2 give the same result as the Xbox's `mul_x2`:
**the two versions share the same color scale**.

Term-by-term correspondence for an object without RLI:
- Xbox: (Σ directional + ambient) × diffuse_mat + ambient_mat;
- D3D: emissive (= ambient_mat) + ambient_D3D × ambient_mat_D3D (= diffuse_mat) + Σ N·L × diffuse_light ×
  diffuse_mat. Same formula.

Our uber-shader (`r3_fixed.vert`) faithfully reproduces the Direct3D 8 formula (material sources, ambient per
light, range, attenuation 1/(a₀ + a₁d + a₂d²), spotlight cone, clamping, linear vertex or table
fog, clamped `MODULATE2X`). The differences observed are below.

### 2.5 Differences to correct (the first one, the normal matrix, is applied: commit 17914b2)

**É1 — normals transformed by the world-view matrix instead of its inverse transpose (important).**
`port/render/vulkan/r3_fixed.vert:85`: `eyeN = mat3(wv) * inNormal`. Fixed-function Direct3D 8 (like the fixed-function OpenGL
that IndirectX used on Mac) transforms normals by the **inverse transpose** of the world-view matrix; the game
turns off `D3DRS_NORMALIZENORMALS` (`src/gli/gli_v14.c:307`). For an object of scale s, the original normal has a
length of 1/s, ours s: the diffuse lighting is wrong by a factor of **s²** (s = 2: 4 times too strong; s = 0.5:
4 times too weak). Decisive clue in the game's code: `GLI_vSendObjectToLights` (`gli_v11.c:506`) and
`GLI_fGetAttenuationFromSphericalLight` (`gli.c:2288`) **multiply the color of the converted lights by
the maximum scale of the object matrix** (`MAT_fn_xGetMaxScale`): this is the exact compensation for a normal
reduced to 1/s. With our normals × s, the compensation doubles the error. The rocks and stones of the scenery, often
enlarged instances, are the first affected: a colored light (blue, purple) saturates there instead of tinting the
RLI. This is the **first suspect for the bluish or purple tint of the stones of Intro_10** and for lighting that is
too dark on shrunken objects.
Correction: compute on the CPU, at each draw, the normal matrix
Nₘ = transpose(inverse(3 × 3 of world × view)) in `r3v_vFillUniforms` (`r3_render_vulkan.c:935`), add it to the
`R3Uniforms` block (`r3_fixed.glsl`, std140: three vec4 or one mat4) and replace `mat3(wv)` by Nₘ on line 85.
It is also used for the generated coordinates (`CAMERASPACENORMAL` of the chrome, `CAMERASPACEREFLECTIONVECTOR`,
`r3_fixed.vert:41-43`): the radius of the chrome reflection on an enlarged object will also become that of the original.
Verification: count the lit draws whose |det(3 × 3 of the world)|^(1/3) departs from 1 (one
`r3d_vStat` line in `r3d_vSubmit`, `R3_D3D_STATS=1`), then compare a capture of Intro_10 before and after.

**É2 — vertex without a normal.** `r3_fixed.vert:65`: the default normal is (0, 0, 1). Direct3D takes a zero
normal: only the ambient and the emissive count. Set `vec3(0.0)` for the lighting.
Limited effect (the game turns off the lighting of sprites).

**É3 — more than 8 lights.** `port/render/r3_render.h:47`, `port/glue/d3d8.c:812`: indices ≥ 8 are ignored.
The GLI does not put more than 8 in a set (`GLI_DX8_vAddLightInCurrentLightSet`, `gli.c:1299`): no effect, to be
kept in mind.

**Points checked without difference**: byte order of the vertex colors (attribute `B8G8R8A8_UNORM`, the equivalent of the
PS3's `.gbar`); `D3DMATERIAL8` / `D3DLIGHT8` layout; row-vector matrices (Direct3D) copied as they
are into GLSL `mat4`; direction of the directional lights normalized; reflection formula; clamped `MODULATE2X`;
linear vertex fog (`D3DRS_FOGVERTEXMODE` = linear set at startup, `gli_v14.c:349`); fog start
extrapolated to zero density (`GLI_vSetFogParams`) and fog color halved for the
characters: original behaviors, to be kept; light types 4, 5, 6 never passed on (filtered by
`GLI_vSendObjectToLights`).

**Other leads for the tint of Intro_10**, if É1 is not enough:
- textures: dump those of the stones (`R3_D3D_TEXDUMP=dossier`) and check their source format (statistic
  `d3dxload` of `R3_D3D_STATS`): the byte swap of 16-bit pixels (4444, 1555, 565) and of the level's light
  map (`GLI_fn_vSetLightMap`) follows the same rule as the 24-bit one corrected on December 10;
- lighting: read for these draws the flags `ds:etat`, the ambient, the colors of the lights (`light`) and the
  fog color (`ds:fog`);
- "overbright" RLI (`ISI_ColISIToRGB` with `GLI_g_a512_xOverLightCoef`): the table must be filled before the
  first object; a zero table darkens, a wrong table saturates.

## 3. Chrome, deformation, sprites, shadows

### 3.1 Chrome (environment mapping)

`1t_d_chrome`, `2t_d_chromeA/B`, `chrome.vc`, `chromeSkinning.hlsl`: the normal is brought into world space
(`ObjectMat`), then projected onto the X and Y axes of the camera: u = 0.5 + 0.5 · (N·X_camera),
v = 0.5 + 0.5 · (N·Y_camera) (constant `cUseFullConstants.y` = 0.5). It is a **reflection sphere in camera
space**, the vertex color being kept (`oD0 = v2`). The PC/Mac does the same thing in the fixed pipeline:
`D3DTSS_TCI_CAMERASPACENORMAL` and a texture matrix of scale 0.5 and offset 0.5
(`GLI_fn_vSetStageTextureAndMatrix`, `gli_v7.c:2322`, `GLI_C_xEnvMapScale`; same thing in `gli_v8.c:1060`). Our emulation (`stageCoord`,
`r3_fixed.vert:41`, matrix applied to the vector (nₓ, n_y, n_z, 1)) is correct, subject to the É1 reservation (with an
unnormalized normal × s, the reflection overflows the sphere on an enlarged object). The A/B variants only choose
the stage that receives the reflection; `2t_d_chromeB` renormalizes the normal.

### 3.2 Deformation (skinning) and morphing

`skinningdeformation.vc` / `skinning.hlsl`: up to 4 influences per vertex among 32 matrices 3 × 4,
position = (1 − Σwᵢ)·P + Σ wᵢ·Mᵢ·P: **the weights are not normalized**, the remainder goes to the rest pose. The
normals are not deformed (the lighting uses the rest normal). `morphing.vc`: P = P₀ + Σⱼ₌₁..₅ kⱼ·Δⱼ
(5 targets at most, coefficients c-50…c-46), before the deformation. On the PC/Mac side all this is done by the CPU
(`DX8_DeformationMatrix.h` incidentally describes the arrays of 32 matrices and of 20 morphing coefficients of the DX8
GLI): nothing to emulate.

### 3.3 Sprites

`c_sprite.psh`: color = texture, alpha = texture alpha × vertex alpha; the vertex color is ignored.
`sprite2dt4.vsh` (HD): vertices already in screen space, 4 sets of coordinates. The PC/Mac turns the lighting off and sets a
white material during the world sprites (`GLI_g_bWorldSpritesInDrawing`): same result if stage 0 is
"texture × diffuse" with white diffuse.

### 3.4 Original shadows

`skinningdeformationshadow.vsh` + `shadow.vc`: **stencil shadow volumes**. Each vertex carries a "focal
point" flag (v5): the vertices of the mesh stay in place, the marked ones are replaced by a single point
(`C_SKINNINGDEFORMATIONSHADOW_FOCUS_VERTEX`), so that the volume is a cone from the character to this point. Black
color. The PC/Mac builds a similar volume on the CPU (`fn_vComputeNewVerticesForNode`,
`src/gli/gli_shadowvol_v9.c`, common vertex at the camera). Our rendering only has to provide the stencil, already emulated.

### 3.5 Xbox effects absent from the PC/Mac

- **Glow / AutoGlow**: average of 4 offset samples (cross blur) of a reduced image, weighted by the vertex
  alpha and a color, then `couleur × c1.a − c1.rgb` (threshold, `AutoGlow0`: product of the averages minus 4 × threshold),
  added to the screen: luminous halo.
- **Mirrors**: same 4-point average, then `couleur × contraste + couleur de correction`: blurred and tinted reflection
  of mirror surfaces.
- **blur**: 4 samples weighted 0.65 / 0.2 / 0.133 / 0.067 (motion blur).
- **bw** (black or white at the 0.5 luminance threshold), **grey** (luminance 0.3/0.59/0.11), **negative** (1 − color).
- **Edge***: luminance difference between opposite points (squared, × 4), dark outlines; `Edge2` blends the
  result with the image (0.35).
- **effect1**: bump mapping (`texbem`) for water or heat distortions.

## 4. Remaster mode (later)

### 4.1 HD effects and their inputs

| Effect | Inputs | Passes | Parameters |
|---|---|---|---|
| **MLAA** (Xbox 360; SPU MLAA on PS3) | final image | 1. edges: luminance (0.3/0.59/0.11) compared with the left and top neighbors, threshold 0.1 → edge texture; 2. weights: search for the length of the lines (8 pixels at most on each side, steps of 2 thanks to bilinear filtering), read of a precomputed 160 × 160 area table (5 × 5 patterns of 32); 3. blending: each pixel blended with its 4 neighbors according to the areas, weighted by their cube | threshold 0.1; size 1280 × 720 hard-coded |
| **Dynamic shadows** (`ShadowMap`, `DynamicShadows`) | scene depth (encoded on 3 bytes RGB/ARG), scene image, shadow map, 256 × 256 noise texture | 1. shadow map seen from the light, **4 cascaded slices** stored in a 2 × 2 atlas; 2. for each pixel: world position reconstructed (inverse projection then inverse view), slice chosen by comparing z with the 3 distances `sliceDist`, **8 Poisson samples** rotated by the noise (PCF), bias 0.0001; 3. `couleur × lerp(1, couleur_ombre, part ombrée)`; PS3 variant (`ShadowMap.cg`, one slice) that writes a mask, then `ShadowBlur` (3 weighted taps) and `ShadowBlendScene` (scene × mask) | shadow color, slice distances, light matrices (4), filter radius 1/409.6 of the atlas |
| **Soft particles** (`c_noov_soft`, `1t_d_soft`) | scene depth | scenery depth reconstructed in view space, difference with the particle: rejected if behind, then alpha × S-curve of the difference (scale `scalar.x`) | `scalar.x` (thickness of the fade) |
| **Red correction** (`redcorrection`) | image | if r/(r+g+b) ≥ threshold, g and b raised to bring back the share of red (softens the saturated reds on a television) | `fRedCoeff` (threshold, target) |
| **Simple glow** (`GlowSimple`) | reduced image | HLSL version of the Xbox Glow | |
| **Depth copies** (`copy_depth`, `copy_quarter_depth`, `copySceneAndDepth`) | depth encoded as color | rewriting of the depth from the texture (for the passes that resume the scene) | |
| **Loading** (`loading`) | | gradient bar at 1280 pixels | start, length |
| `blendTexs` | image | average of 4 pixels (downsampling) | |

### 4.2 What our Vulkan rendering would need

- **Intermediate target**: draw the scene into an image with color + sampleable depth (today the
  offscreen back buffer B8G8R8A8 + D24S8 already exists; make its depth readable, or copy it), then a
  chain of full-screen passes before presentation. The native depth avoids the PS3's RGB encoding.
- **MLAA**: replace with SMAA 1x (same family, free area tables) or FXAA; two intermediate images
  (edges RG8, weights RGBA8); option "Antialiasing: none / FXAA / SMAA", or native MSAA (simpler: everything
  is rendered in one pass, Vulkan resolves).
- **Dynamic shadows**: the geometry of the characters seen from the main light of the sector is needed. The GLI already
  knows which objects are characters (`GLI_g_bSendingACharacter`): replay their draws in a depth
  pass into a cascaded shadow map (2 to 4 slices, 1024² to 2048²), then a full-screen composition
  pass (reconstruction of the position from the depth, PCF 8 to 16 taps, shadow color). Options: "Shadows:
  original (volumes) / dynamic", quality (size, slices). `StaticShadows` no doubt refers to the baked
  shadows of the scenery already in the RLI.
- **Glow / AutoGlow / Mirrors**: image reduced to a quarter, 4-tap cross blur (one or two iterations), weighted
  addition. The Xbox applied them to the marked materials; the corresponding material flags will have to be found in the
  GLI ("heat"/"mirror" reflection of `ulReflectionType`).
- **Soft particles**: it is enough to bind the scene depth to the pixel shader during the transparent
  draws without depth writes, and to attenuate the alpha according to the difference (option "Soft particles").
- **Image corrections**: `redcorrection`, saturation, gamma, possibly a sharpening filter after
  scaling; simple user options. The effects `bw`, `grey`, `negative`, `blur` are used for the Xbox's special
  sequences; they can be offered as filters.
- **Filtering**: trilinear already requested by the game (`bTriLinearWanted`, `gli_v14.c:324`); add anisotropic as an
  option (a simple field of `VkSamplerCreateInfo`).
- **Internal resolution**: the HD version fixes 1280 × 720; we can render at the size of the window, or even above
  (supersampling), since the MLAA/shadow shaders have to be rewritten anyway.

### 4.3 `Ubi.ini` (HD) settings related to rendering

| Key | HD value | Role |
|---|---|---|
| `Gli_Mode` | `0 - 1280 x 720 x 16` | display mode (adapter, size, depth) |
| `TnL` | 1 | hardware transform and lighting |
| `TriLinear` | 1 | trilinear filtering (same key as the PC/Mac) |
| `DynamicShadows` | 0 | HD dynamic shadows (shadow map) — turned off in the demo |
| `StaticShadows` | 0 | static shadows (probably the projected shadows of the scenery) |
| `Video_BPP`, `Video_WantedQuality`, `Video_RealQuality`, `Video_AutoAdjustQuality` | 32, 2, 2, 1 | video quality |
| `TexturesFile`, `TexturesQuality`, `TexturesCompressed` | `Tex16.cnt`, 16, 0 | bank of uncompressed 16-bit textures |

## 5. For the record: useful details

- Color scale: 0x80 = 1.0 after the final × 2; do not "correct" the brightness by removing a × 2.
- The HD captures are brighter and more contrasted than the original: MLAA, red correction, rendering of the
  16-bit textures, and above all shadows and glow absent from the PC/Mac. A fidelity comparison must be made with the PC
  or the Mac, not with the HD version.
- The `.gbar` order of the PS3's vertex colors comes from the big-endian ARGB order of `D3DCOLOR`: the same
  problem as that of the Mac data, already solved on our side.

**Verified (Intro_15)**: the scenery is not lit (LIGHTING 0); its color is RLI × texture on stage 0, then
MODULATE2X × ramp of the light map on stage 1 (256×256 texture black→white, V coordinate = `d_xLightMapU`):
the correction of the normals does not affect it. The overbright table is identical to the snapshot of the original.
Depth: D32_SFLOAT on Apple (no D24S8), near plane 0.25, precision equivalent to 24 bits.

## 6. Xbox 360 sources and decrypted executable (Dec. 14, 2026)

- **Complete Xbox 360 copies**: `RaymanXBLA_Extracted/psm/` contains the same 128 sources as the PS3 (minus
  `blendTexs.psh` and `copy_quarter_depth.psh`), with CRLF line endings. The copies of the PS3 demo are **truncated**:
  a few stray bytes replace the end of each file (final brace, last line), a defect of the
  decryption. Take the Xbox 360 copies as the reference. `ShadowMap.psh` (4 slices, § 4.1) and the
  `MLAA_*.psh` sources exist as text only on the Xbox 360 side.
- **Table of loaded shaders** (`Default.exe`, loading function around 0x8220f798): the HD engine loads
  by name all the Xbox effects (Glow, AutoGlow, AutoGlow0, Mirrors, effect1, Edge1/2, Blur, BW, Grey,
  Negative), the layer combinations, `C_NOOV_SOFT`, `shadowmap`, `shadowblur`, `shadowblendscene`,
  `redcorrection`, `copy_depth`, `copysceneanddepth`, `loading` and the three MLAA passes, each into a field of
  the same structure. The 2003 Xbox effects are therefore present in the HD engine, not only in the files.
- **Per-level settings file `.spc`** (HD reader around 0x822b1300; Xbox 2003 around 0x6cd00 of `Default.xbe`;
  absent from the PC and the Mac). Text: `SPC v2`, a `[Gamma]` section (three reals, R G B), a `[Glow]` section
  (two reals), a number then as many texture names (`dossier\nom.tga`). **Lines starting with `;` are
  skipped** (verified in both executables): they serve to disable a texture without removing it.
  The HD version ships none; the **2003 Xbox** version (`Rayman 3 - Hoodlum Havoc (Europe)…/extracted/gamedatabin`)
  has **59 of them, one per level**.
  - **[Gamma] = grading of the baked lighting.** Xbox 2003: values kept at 0x1f39c4…cc; if all three
    are 1, identity tables; otherwise three tables of 256 entries, table_c[i] = 255 · (i/255)^(1/g_c). They are applied
    in a conversion of the ISI colors (4 components of 16 bits) to ARGB (Xbox around 0x51800, called once, when
    the geometric elements are built, around 0x5e6e8). For each vertex:
    1. R, G, B clamped to [0, 255], then c²/255 × attenuation (attenuation clamped to 1): same computation as
       `ISI_ColISIToRGBForLightmapWithoutTexture` of the Mac (`src/isi/isi.c`);
    2. **fixed HSL adjustment** (function around 0x51530, arguments 0.85; 10; 1.4): conversion RGB → hue,
       saturation, lightness (classic HSL formula, L = (max + min)/2), then
       **L' = clamp(0.85 · L + 10/255, 0, 1)** (contrast reduced by 15%, blacks raised by about 4%, whites
       capped around 0.89) and **S' = min(1.4 · S, 1)** (saturation + 40%), hue unchanged, back to RGB
       (function around 0x51490, hue ± 120°). This adjustment does not depend on the `.spc`: it always applies;
    3. gamma table of the channel;
    4. alpha × constant, then ARGB storage.
    The HD version keeps the same constants (0.85; 10; 1.4 in the function around 0x821e4f10). Overall effect: baked
    lighting that is **more saturated, less contrasted** than on PC/Mac, then darkened and tinted per level.
    g < 1 darkens the channel: 0.8 0.8 0.8 (the most common case) darkens the
    midtones; Swamp_82 (0.3 0.75 0.85) removes almost all the red, hence a blue night; BonusTXT and menumap
    are 1 1 1. This is a **per-level color grading, specific to the Xbox**, which the PC and the Mac do not have. The HD version
    keeps the code (value at 0x82837fa4, read around 0x821e5788) but, without a file, stays neutral.
  - **[Glow]**: two reals passed to the glow (46 levels out of 59: 0.2 and 0.1; 0 0 turns the glow off: BonusTXT, Fact_22,
    menumap, the three Sk8; HD without a file: 0.3 and 0.12). Probable role: intensity and threshold of
    `AutoGlow`/`Glow` (§ 3.5), to be confirmed in the code of the pass.
  - **List**: each active texture receives the flag 0x8000 (field +0x70 of the HD texture): these are the textures
    that "shine". **65 distinct active textures** over all the levels, the most frequent being
    `charact\newredlum.tga` (red lum, 38 levels); then the effects of Knaar_60 (rays, flames), the sk8 levels, the
    moon and the stained glass of the swamps, the shooting stars of wood_11, etc. The names are those of the game's textures
    (same tree as the PC/Mac): the list can be applied as is to our data.
  - For us: read the `.spc` files **from the user's Xbox extraction** (never copied into the repository), like
    the PC videos. The gamma applies without a new render pass (tables in the conversion of the RLI); the glow
    requires the chain of passes (`plan_ameliorations.md` § 5).
  - **Written** (`port/glue/r3_xbox_grading.c`, settings `XboxGrading` and `XboxDataDir`): HSL adjustment then curves,
    applied to the colors already converted by the Mac code, at the two places where the GLI computes them
    (`gli_v7.c`, `gli_v12.c`), **including the array of light map colors** of `gli_v12.c`: it is this one
    that colors the scenery (without it, only the objects changed). Measurement on mount_4x (mean R G B of a capture):
    Mac 95 93 112; HSL adjustment alone 76 76 112; with `mount_4x.spc` 59 72 111. Known difference: the Xbox started
    from a single conversion (components squared × attenuation); here the Mac conversion is kept, which already squares
    the array of light maps but not that of the objects. Not yet compared with an Xbox capture.
- The names `g_f…`/`g_v…` (contrast, saturation, depth of field, distortion, outline, fur, X-rays…)
  present in the executable belong to a common Ubisoft library: no Rayman 3 HD shader
  uses them.
