# Data packs (tools/pack)

*[Version française](../packs.md)*

A pack is a data folder for the port (`R3_DATA_DIR`), assembled by `tools/pack/r3pack.py` from the user's own
copies (Mac, PC, Xbox 2003, Rayman 3 HD, Better Rayman 3 HD). It is written to a folder of the user's, never to the
repository: it contains data from Ubisoft and from third parties. Choice of sources per element:
`plan_ameliorations.md` §4.1.

## Usage

```
python3 tools/pack/r3pack.py --sources=SOURCES.json --profil=fidele|restaure|remaster --sortie=DOSSIER \
        [--ordre=gros|petit|source] [--liens] [--ecrans=mac|br3hd] [--jobs=N] [--verifier[=a,b]] \
        [--niveaux=a,b] [--sans=base,niveaux,textures,films,reglages,ecrans]
```

`SOURCES.json` gives the paths (see the header of `r3pack.py`); only the `mac` source is mandatory (base of the
pack). `--liens` creates symbolic links to the unchanged files instead of copying them. `--niveaux` limits the
conversion to a few levels (trial: incomplete pack). `--sans=base` completes an existing pack without copying the Mac
data again (for example `--sans=base,niveaux,textures,reglages,ecrans` only adds the movies); its `pack.json` is merged. In
`Videos/`, the Mac movies replaced by `films/` (picture and `.mp3` tracks) are removed; what remains is the `.smil` files
(opened by the game, the port then plays `films/`) and feral, zonic (specific to the Mac). The `pack.json` report gives the
origin of each element.

| Element | faithful | restored | remaster |
|---|---|---|---|
| levels | Mac | Mac | Mac |
| `.spc` settings | — | Xbox 2003 | Xbox 2003 |
| textures | Mac | Mac + larger Xbox textures | Better Rayman 3 HD → HD → Xbox → Mac |
| loading screens | Mac | Mac | Mac (`--ecrans=br3hd`: screens redrawn in 16:9) |
| movies | PC (`.bik`) | Xbox 2003 (`.xmv`) | HD (`.bik`) → Xbox 2003 → PC |
| sounds | Mac | Mac | Mac (HD sounds: to come, `son_hd.md` §6) |

## Byte order

Only the levels (`.lvl`/`.ptr`) depend on it: big-endian on Mac and HD, little-endian on PC and Xbox 2003.
The `.cnt` archives, the GF images and the sound banks are little-endian everywhere. `--ordre` chooses the order of the
levels in the pack (`source`: that of the Mac, without conversion).

Conversion (`tools/pack/niveaux.py`):
1. **Byte swap** field by field, following the map from `tools/pack/carte_ordre.py`: exactly the intervals
   that the reference translator (`tools/loader/translate.py`) swaps when it reads a big-endian file
   (scalars and pointers of the typed instances, words of the unknown fields, bulk data typed or by word, design
   variables), plus the 16-bit count at the head of the octree face lists, which the game reads in the order of the
   data (`COL_M_xOctreeNbFaces`). `.ptr` files: all their words.
2. **Variant**: the port deduces the length of the path in the level header from the byte order
   (`R3N_fn_ulLevelPathSize`: 1024 in big-endian, 260 in little-endian). Going from one order to the other removes or adds
   764 bytes at that place and adjusts the relocated words, the targets in the level zone, the external pointers and
   the raw offsets of sound events. A path of more than 259 characters does not fit in little-endian
   (error).

Checks (`niveaux.py convertir … --verifier`, or `r3pack.py --verifier`):
- **a.** byte swap alone, read back by `translate.py --variante=<origine>`: native image identical byte for byte to
  that of the original file (except for the octree counts, which the loader keeps in the order of the file);
- **b.** round trip (target order, then original order): files identical to the original;
- **c.** `translate.py` on the result: 0 errors.

Results (14 December 2026): a, b and c correct on Mac → little-endian (mount_4x, intro_15, crush) and PC →
big-endian (mount_4x, intro_15), that is up to 390,000 checks per level without error; the port loads the
fix, menumap and mount_4x converted to little-endian and displays the same scene as with the Mac data. The map of a level
takes 30 to 40 s to compute (cache: `build/pack/`); `--jobs` converts several levels at a time.

## Replacement textures

`remplacements/tex32/<dossier>/<nom>.gf` (and `remplacements/vignette/…`): complete GF images, in the format of the game
(`tools/pack/gfio.py`):
- orientation chosen by comparison with the Mac texture (some HD DDS files are flipped);
- texels with zero alpha recolored from their neighbors ("push-pull" pyramid), like the 108 Mac textures that
  are (no dark fringe when filtering);
- complete mipmap chain (2 × 2 averages), like the original data.

Choice of the source: the first one in the order of the profile whose texture is larger than that of the Mac **and**
resembles that of the Mac (mean difference of the premultiplied colors, at the Mac size, at most 20 out of 255); otherwise the
next one, otherwise the Mac. Explicit exclusions (`EXCLUSIONS` in `r3pack.py`): the HD font `texts\typoray3`
(controller buttons in place of the PC symbols). Result of the remaster profile (14 December 2026): 2,199 textures
(Better Rayman 3 HD 1,272, HD 926, Xbox 1), 2.1 GB, 15 min; median difference 2; 147 HD DDS files flipped
relative to the Mac (systematic in the HD version); 105 textures where a source is rejected, genuinely different drawings: red lum
redrawn as a star in the HD version, booklet, Razoff's bullet or the tongue of the Black Lums' chief replaced in Better
Rayman 3 HD. These new drawings could become a separate option; by default the original drawing is
kept.

The port reads `remplacements/tex32`: when a texture is sent to the driver, the image from the pack replaces it if it is
larger and has the same proportions; the game keeps the original dimensions in its structures (`TexturePack`, 1 by default;
`portage_natif.md`, "Replacement textures from packs"). `remplacements/vignette` (loading screens,
`--ecrans=br3hd`) is not read yet: the game keeps the Mac screens.

## Xbox effects of the pack

Except in faithful, `reglages_pack.ini` enables the Xbox effects. Three need no file (`XboxScreenFx`,
`XboxLensDrops`, `XboxMirrorBlur`). `XboxGrading` takes the tint of the level from the `.spc`; without it, only the common
adjustment remains. `XboxGlow` takes from it the list of textures that glow: without a `.spc`, no effect. Without an `xbox`
source, the pack therefore enables the first four and leaves `XboxGlow` aside (before 23 December 2026, it did the opposite for
`XboxGrading` and `XboxGlow`).

`r3pack.py` never writes through a link: the `pack.json` and `reglages_pack.ini` of a pack taken as a base are not
carried over, and a link already present in the output is removed before writing. Before 23 December 2026, `--liens` with a
pack as the `mac` source overwrote the `pack.json` of that source.

## Movies

Copied into `films/` in the pack, which the port reads before the PC and Mac movies (`port/video/common/r3_movie.c`: `.mp4`,
then `.bik`, then `.xmv`). The Xbox `.xmv` is read by ffmpeg ("version 1" warning, without effect; tried
with `ubi.xmv`). A movie comes whole from a single source: the edits differ (intro of 165.8 s on
PC/Mac, 158.4 s on Xbox, 156.7 s in HD).

## HD level set (`--jeu=hd`, experimental)

Source `hd_niveaux`: the GAMEDATABIN folder of Rayman 3 HD (Xbox 360). The HD level set is taken as a whole,
fix included (a level points into its fix); it replaces that of the Mac. For each level, `tools/pack/niveaux_hd.py` chains
the typed HD walk (`walk.py --hd`, level and transition), the conversion to the Mac layout
(`tools/loader/hd_to_mac.py`) and, with `--verifier`, the read-back by `translate.py`. The result then goes through
`niveaux.py` for the chosen byte order. The 64 textures that the HD levels request and that the Mac archives
do not have (menus and art gallery of the HD version, 4 level textures) are added to the replacements from the DDS files.

Measurements of 14 December 2026:
- the 59 levels convert and read back without error (fixes along the way: empty transitions without `.ptr`;
  little-endian octree count in the transitions too, read correctly by the schema in the HD variant);
- in game (40 s each, no crash, correct rendering): Intro_10, Snipe_00, Fact_22, Knaar_60, Tower_40, Sk8_00,
  Moor_19 in big-endian; menumap, Mount_4x and Intro_10 in little-endian from a pack (`--jeu=hd --ordre=petit`),
  checks a, b and c correct;
- conversion of one level: 30 to 60 s (HD walk, conversion, read-back), then the order map.

To do before the HD set is presentable:
1. **texts**: unreadable in the menus and the levels (tutorial bubbles, instructions). Fonts and text
   handles of the HD fix (second set of fonts, 207 handles reduced to the 131 of the Mac by approximate matching);
2. **character shadows**: the HD version does not have the edge lists of the shadow volumes; compute them at conversion
   (adding data to the zone and pointers to the `.ptr`);
3. **achievements**: HD procedures 877 and 878 (and 97, function 451) empty; to be connected later to achievements of the port;
4. **textures**: the `tex32` replacements are read by the port; to be checked for the 64 textures specific to the HD version,
   which the Mac archives do not have;
5. **sounds**: Mac banks; to be checked that the HD version does not call missing events.
