# Data pack for the PS Vita (2026-12-16)

*[Version française](../pack_vita.md)*

The `vita` profile of `tools/pack/r3pack.py` assembles a data folder for the console, to be copied as is into
`ux0:data/rayman3` (without `--liens`: the memory card does not follow links to the Mac). Like any pack, it contains
Ubisoft data: it goes into a folder of the user's, never into the repository.

```
python3 tools/pack/r3pack.py --sources=SOURCES.json --profil=vita --sortie=DOSSIER [--jobs=N] [--verifier]
```

## Constraints of the console

- Video memory: 64 MB reserved by the renderer (Swamp_60 in faithful mode: 28.5 MB); movies need ~16 MB of free video
  memory on top. Textures in 16 bits by default (`tex16.cnt`), except those with a transparency gradient, read from
  `tex32.cnt` (`TexturesAlpha32`, `portage_natif.md`).
- Movies: SceAvPlayer, H.264 **Baseline** only (the console's decoder does not start on Main with B
  frames), sound separate in Ogg Vorbis (stb_vorbis).
- Slow processor: everything that can be done when building the pack rather than at load time is a gain.

## First part (done): nothing to change in the engine

| Item | Source | Conversion | Why |
|---|---|---|---|
| Levels (`.lvl`/`.ptr`, fix) | Mac | little-endian (`--ordre=petit`, profile default), checks a, b, c of `packs.md` | the console's order: the loader no longer has to swap the bytes |
| Per-level settings (`.spc`) | Xbox 2003 | copy into `GAMEDATABIN/<niveau>/` | grading, glow and reflections without a separate Xbox folder (`XboxDataDir=ux0:data/rayman3`) |
| HD movies (11) | Rayman 3 HD (Xbox 360), Bink 1280×720 | H.264 Baseline 3.1 960×544 (16:9), Ogg sound per language | already done by `tools/video/convert_films.sh` |
| Movies without an HD version (9: balloon, brkplier, bulb, crzplier, hammer, harry, james, satyr, toilet) | **Xbox 2003**, WMV2 640×480, PCM sound | H.264 Baseline 640×480, Ogg sound | instead of the PC (4:3 picture of 320×300 enlarged); clean edits (balloon: 879 frames versus 917 on PC) |
| feral, zonic | Mac | H.264 Baseline | logos specific to the Mac |
| Textures | Mac (`tex16.cnt` and `tex32.cnt`) | none | `tex32.cnt` is used for textures with a transparency gradient |

The replaced movies are removed from `Videos/` (the `.smil`, which the game opens, stay).

Build (`r3pack.py --profil=vita --jobs=4 --verifier`): 59 levels converted, checks a, b, c without error;
59 `.spc`; 22 movies (HD 11, Xbox 9, Mac 2); 1.6 GB; about 1 h 40, mostly the movies. Trial under Vita3K
(`R3_VITA_DATA=<pack> tools/native/vita3k_jeu.sh`): little-endian order detected, 60 frames/s, no libgxm failure.

The pack contains `reglages_pack.ini`, which enables the Xbox effects (`XboxGrading`, `XboxGlow`, `XboxScreenFx`,
`XboxLensDrops`, `XboxMirrorBlur`) and `TexturesAlpha32`. The port reads it when the user's `Rayman3Port.ini`
does not give the key. `XboxDataDir` can stay empty: the `.spc` are taken from the pack. Trial under
Vita3K, Swamp_60: the pack's `.spc` read (gamma 0.75, glow 0.2 ± 0.1), 57 frames/s, user's ini intact.

## Later: requires work in the engine

1. **PlayStation gamepad prompts.** The Mac shows Escape and the arrows. Rayman 3 HD (PS3) has the font
   `texts\typoray3_ps2` (△ □ ✕ ○, L1/R1, L2/R2) and the frame `menu\mnu_gen` with PlayStation buttons. To check: that
   each cell of the font replaces the same action as the Mac's cell; the HD frame is made of wood (the Mac's of
   stone): its cutout must match, otherwise add only the buttons to the Mac's frame.
2. **16:9 loading screens** (`loadingb_01…08` from Better Rayman 3 HD, reduced to 960×544, the screen size)
   and **HD title screen** (1,280×720 per language): the game does not yet read `remplacements/vignette`, and the screen is
   drawn in the 4:3 band (2D reframed); a full-screen case will be needed for a 16:9 picture.
3. **Compressed textures.** The Vita reads DXT1 (4 bits per pixel) and DXT5 (8 bits, 8-bit alpha): opaque
   textures in DXT1 at twice the Mac's size for the same memory as the current 565; transparent textures in
   DXT5 (at the Mac's size: half of the 4444 and fine alpha; at double: twice the 4444). Sources: Better Rayman 3
   HD → HD → Xbox 2003 ×2 (already in DXT: blocks copied without recompression, mipmaps to be added). To do: DXT1
   and DXT5 formats in the rendering interface (GXM: native; Vulkan on Apple chip: BC1/BC3), `D3DFMT_DXT1`/`DXT5` in the
   D3D layer, replacement loader for a compressed file, profile that reduces, compresses and caps with a
   budget per level (the HD version's texture lists per level). To check: the block layout required by GXM.

## Ruled out

- HD sounds (PS3, 48 kHz): 2 MB of sounds brought to 8–9 MB, plus the decoding, for the console's speakers.
- HD level set: texts and shadows still broken (`packs.md`).
- 4K textures: over budget.
