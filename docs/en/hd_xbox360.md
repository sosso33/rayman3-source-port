# Rayman 3 HD Xbox 360 (XBLA): data compared with the PS3 and the Mac (study of 2026-12-11)

*[Version française](../hd_xbox360.md)*

**Goal.** Find out what the Xbox 360 copy (`RaymanXBLA_Extracted`, extracted from the XBLA package) brings compared with
the PS3 copy already studied (`docs/en/format_dbg_hd.md`, `docs/en/shaders_hd.md`, `docs/en/son_hd.md`). Read-only; nothing
from Ubisoft in the repository.

**Summary.**
- **Same game, same content as the PS3.** Same 61 level folders, same `.dbg`, same 12 videos, same shaders, same
  loading screens. The level data was binarized two days earlier (18 January 2012 versus the 20th
  for the PS3), with the same structure.
- **The Xbox copy is intact**, unlike the decrypted PS3 copy, in which the last bytes of each file
  are damaged. It therefore serves as a **clean reference** for everything that is common.
- **Textures: the same, byte for byte.** The 1,458 textures used by the Xbox levels are identical to the
  PS3 DDS, apart from the swapped 16-bit word. The PS3 has 1,065 extra textures, which the levels do not use.
- **Videos: same pictures.** The 1280×720 Bink files are identical. Only the damaged ends on the PS3 side differ, and
  the audio of the menu videos, encoded separately but from the same mix (correlation 0.99).
- **Shaders: same sources, except the cast shadow.** The Xbox `ShadowMap.cg` handles **4 cascades** (4 light
  matrices), versus a single one on PS3. The compiled caches are specific to each console.
- **Sound: XMA2** (Xbox codec) instead of the PS3's ATRAC3, in the same container. Separate study: see §6.

## 1. Files

| | PS3 (decrypted trial) | Xbox 360 (XBLA) |
|---|---|---|
| Executable | `EBOOT.BIN` (encrypted) | `Default.xex` 9.1 MB, plus `ArcadeInfo.xml` (achievements, leaderboard) |
| Levels `GAMEDATAbin` | `.lvl` `.ptr` `.dbg`, 797 MB | the same, **plus** `.btf`/`.bhf` (textures), 1.4 GB |
| Textures | `Gamedata/World/Graphics/TexturesDDS/`, 2,542 DDS, 584 MB | in `GAMEDATAbin`: 115 pairs `.btf`/`.bhf` |
| Videos | 12 Bink 1280×720 | the same 12 |
| Shaders `psm` | 130 files | 128 (without `blendTexs.psh` or `copy_quarter_depth.psh`) |
| Sound `WORLD/SOUND` | `.HX3`, `STATIC.HSX`, `STREAM.H00/H01` (ATRAC3) | `.hxx`, `Static.hsx`, `Stream.h00/H01` (XMA2) |
| Settings | `Ubi.ini` | no `.ini` |
| `Drivers` (sound themes) | 6 files | the same 6 |

## 2. Levels and `.dbg`

- Same 422 common files (`.lvl`, `.ptr`, `.dbg`, `.bnh`…), **of the same size**, except `fix.lvl` (PS3 larger
  by 43 KB) and `fix.dbg`.
- Header of the `.lvl`: version 0x36f (Xbox) versus 0x370 (PS3), binarization dates of 18 and 20 January 2012.
- Within a level, the relocations are **at the same positions** (3,981 for `crush`, 49,348 for `wood_10`). The
  differing words (0.05 to 0.1%) are mostly pointers, whose target changes because `fix` is laid out
  differently, and small indices (`00xxff00`, no doubt texture or channel numbers). The content of the
  levels was not compared more finely.
- `.dbg`: `tools/hd/dbg.py` reads the Xbox `.dbg` without change. The summary by type of `wood_10` is identical to
  the PS3's (155 lines). The names in `build/hd/noms_*.json` are therefore valid for both versions.

## 3. `.btf` / `.bhf` textures

**Format.**
- `.bhf` (header, big-endian): u32 count, then entries of 276 bytes:
  u32 size of level 0, u32 offset of level 0 in the `.btf`, u32 size of the mipmaps, u32 offset of the
  mipmaps, then the name (`texts\typoray3.dds`, 260 bytes with zeros).
- `.btf`: the raw data, aligned on 4 KB.
- Level 0 is **linear** (no Xenos tiling): these are the DXT blocks of the PS3 DDS, with **each 16-bit
  word swapped**.
- The mipmaps are stored differently from the DDS. They were not decoded, but they can be recomputed.
- Neither dimensions nor format in the `.bhf`: they must be taken from the PS3 DDS of the same name, or from the
  level's texture structures.
- A level has a `<niveau>_2.btf` (its textures) and a `transit_6.btf` (transition textures). `fix.btf` contains
  166 textures, including the menus.

**Comparison with the PS3** (working tool: level 0 swapped and compared with the DDS of the same name):

| | Textures |
|---|---|
| Distinct in the Xbox `.bhf` | 1,463 (3,378 repetitions between levels) |
| Identical to the PS3 DDS (level 0, byte for byte) | **1,458** |
| Same picture flipped vertically | 2 (`lan_backsky01`, sky of Moor_19; `mar_plan_begoraz`, "WANTED" poster) |
| Variants of an interface picture | 3 (`controller_ps3`, `ps3_controller`, `leaderboard_background_ps3`) |
| PS3 DDS absent from the Xbox `.bhf` | 1,065: not referenced by the levels (PS2/GameCube remnants: `*_ps2`, `gc_bonus/`…) |

- Formats: DXT1 (995) and DXT5 (468), at the **same dimensions** as on PS3. The HD textures are therefore the same
  on both consoles.
- For a future texture pack, the PS3 and the Xbox are equivalent. The Xbox additionally provides the **exact list of the
  textures used** per level.

## 4. Videos

| Video | Result |
|---|---|
| `intro`, `outro`, `ubi` | identical byte for byte |
| `fact22`, `kna60`, `mount4x`, `swamp51`, `trailer`, `Logo_ESRB` | identical except the last 4 to 12 bytes, damaged on the PS3 side |
| `menu10`, `menu20`, `menu30` | identical pictures (infinite PSNR, same number of frames); the 5 audio tracks (languages) re-encoded: same mix, correlation 0.99, Xbox level lower by 0.4 to 0.7 dB |

For a future player, the two copies are equivalent. The Xbox copy is the only one with complete files.

## 5. `psm` shaders

- 128 common files. 109 differ only in the last 16 bytes, damaged on the PS3 side: the Xbox sources are
  **readable in full**.
- `ShadowMap.cg` really differs. The Xbox version takes 4 light matrices (`lightViewProjMat1` to `4`, registers
  c8 to c23), separates the inverse view and projection, and reads the scene (`SceneMap`, s2). It is a **cascaded** shadow.
  The PS3 has only one. To be taken up in `docs/en/shaders_hd.md` §4 for the remaster mode.
- Compiled caches: `pixelShaderCache_xenon.bin` and `vertexShaderCache_xenon.bin` (Xbox), `*_ps3.bin` (PS3). Both
  consoles have both families, which differ between the copies.
- Absent on Xbox: `blendTexs.psh` and `copy_quarter_depth.psh`, specific to the PS3.

## 6. Sound

Detailed study: `docs/en/son_hd_xbox360.md`; reader: `tools/sound/hxxread.py`.

- `.hxx` banks ("Export project for XBOX"), same big-endian container as the `.HX3`. Sounds in **XMA2**,
  2,048-byte packets; the format 5 in the header is Hxaudio's codec number, not the Microsoft code.
- **Same recordings and same mix as the Mac** (correlation 0.995), at the Mac's sampling rates (11 or 22 kHz),
  resampled for a length that is a multiple of 128 samples: hence the "odd" sampling rates.
- **No quality gain**: useful bandwidth 5.1 / 10.3 kHz (Mac 5.5 / 11; PS3 ≈ 15 kHz), plus an encoding loss.
  **The PS3 remains the source for an "HD sounds" mode.**
- The Xbox copy is intact: it serves as a reference for the metadata that the PS3 copy lost (ends of indexes).
- In passing: the PS3 lacks 126 `Play_VDr_GENE_*` events that the Mac and the Xbox have.

## 7. Uncertainties

- The content of the levels was compared only superficially: structure and positions of the relocations. `fix.lvl` differs
  more markedly (43 KB) and was not studied.
- The Xbox mipmaps were not decoded.
- The `Default.xex` executable was not opened. It is encrypted and compressed like any XEX; it is Ubisoft
  code, to be kept out of the repository.
