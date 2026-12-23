# Game data (GAMEDATABIN): Mac and PC

*[Version française](../donnees_jeu.md)*

Survey of 2026-12-08, on the Mac 1.0.2 data (`Applications/Rayman 3/Data/GAMEDATABIN`) and PC data
(`$R3ENV/pc/Gamedatabin`).

## Byte order

The Mac data is **big-endian**, the PC data **little-endian**. The port must load both:
- the Mac data is used for tests, because the reference code comes from the Mac version;
- the PC data is easier to find, and most of the target platforms are little-endian.

**Detection by the header**, verified on the 460 `.lvl` and `.ptr` of both versions, without exception: take the
first non-zero word among the first two words of the file. It is small (< 0x10000) in only one of the two orders, and
that one is the file's.

| File | Start | Mac example |
|---|---|---|
| `fix.lvl` | 0, then signature 0x36c, 0x1c3, 0xb2, 2, build date | `00000000 0000036c 000001c3` |
| `<niveau>.lvl` | count, address, then the same signature 0x36c, 0x1c3 | `0000001f 0a0b00fd 0000036c` |
| `transit.lvl` | 0, 0x38, 0x4d4… | `00000000 00000038 000004d4` |
| `.ptr` | number of 8-byte entries (`fix.ptr`: size = 4 + 8 × count) | `00004883 00000000` |

The signature 0x36c / 0x1c3 of the `.lvl` can serve as an additional check.

## Content differences

The Mac data is **not** simply the PC data byte-swapped:
- same size for only 59 `.lvl` out of 123;
- different number of pointers in 46 `.ptr` out of 115 (Mac − PC: from −80 to +125);
- textures split differently: Mac `tex16.cnt`, `tex32.cnt`; PC `tex16_1/_2.cnt`, `tex32_1/_2.cnt`;
- identical byte for byte: the sound banks `.hxc` and `.bnh`, `.hst`, `.hos`;
- `vignette.cnt`: same size and same 16 files, with identical content once decrypted, but the order of the
  entries changes. The XOR key depends on the rank, so the raw bytes differ.

### Cause of the level differences (analysis of 2026-12-08)

**A single layout difference**: in the header of each level, the path field at zone+0x48
("Random<loadingb_,1,8>") occupies **1024 bytes on Mac** (`_MAX_PATH` of the Macdoze layer) versus **260 on PC**,
hence +764 bytes right from the header of every level. The table of type sizes compiled into the executable
(`PLD_g_stBinaryInfo`, data+0x10fa0) is identical in `Rayman3.exe` over its first 241 entries. Thousands
of structures then follow one another without a shift (crush: only two differences over the whole file).

**All the rest is content**: levels rebuilt for the Mac (fix.lvl and crush dated 9 Dec. 2003 on Mac,
20 Feb. 2003 on PC):
- menus in 512 × 384 on Mac versus 320 × 240 on PC;
- different texture fields (0x235 versus 0x378; 5 to 9 versus 1, no doubt reduction levels);
- geometries redone (tower_30: a mesh of 380 KB versus 224 KB), lists of different lengths;
- reals within 1 or 2 ULP, computed on another processor;
- fix.lvl texts rewritten for the Mac ("To play, press Return.", CD messages) and key names.

Consequences:
- the test reference remains the Mac executable with the Mac data; the PC data will not reproduce the
  Mac behavior to the bit;
- never mix a fix of one version with the levels of the other (pointers to the fix, check word);
- ~30% of the words are not 32-bit words (16 bits, bytes, strings): the conversion is guided by the types,
  not a word-by-word swap.

### .lvl / .ptr format

- `.lvl`: number of external pointers (u32), then the zone, read in one block. The loader walks it with a cursor and
  the sizes from `PLD_g_stBinaryInfo`.
- `.ptr`: number N of internal pointers, N entries of 8 bytes (target zone, offset of the word in the loaded zone;
  the loader adds the start of the target zone), then the external entries of 16 bytes (offset, zone of the pointer,
  target offset, target zone). Zones: 0 fix, 1 level, 2 and 3 transition. The entries are not sorted and their
  order differs between Mac and PC: to be treated as a set.
- There are **tables of non-relocated offsets** in the zone, absent from the `.ptr` (crush, Mac 0xfda88): in
  64 bits, these offsets change too and will have to be translated.
- Level header (zone): +0 `PLD_tdstLevelHeader.ulFixChecksum`, compared with the checksum of the fix; never
  equal in the Mac levels, hence the message "level checksum doesn't match" without consequence
  (`bugs_originaux.md`, "Game data");
  +4 signature 0x36c, 0x1c3, 0xb2, version 2; +0x14 date (44 bytes); +0x3c memory sizes; +0x48 path.

## Other resources

| Resource | Mac / PC | Portable loader |
|---|---|---|
| `.cnt` archives | same format, **little-endian on both** (the Mac swaps on read) | a single reader |
| Textures | Mac `tex16.cnt`, `tex32.cnt` (2,451 entries); PC one archive per CD, `tex*_1.cnt` (CD 1) and `tex*_2.cnt` (CD 2), 630 identical duplicates, 1,399 names; 1,052 extra entries on Mac, none targeted by the levels (partial survey) | open `_1` and `_2` and merge; key `dossier\nom` case-insensitive; 16 or 32 bits depending on the configuration. **Done** (2026-12-12): merged virtual archive, `port/r3_cnt.c` (`portage_natif.md`, "PC data") |
| GF images | same format; 32→16-bit dithering redone (±1 to 2 levels), a few touch-ups | a single decoder; on a little-endian host, planes read in order |
| Sounds (`.hxc`, `.bnh`, `.hst`, `.hos`) | identical, little-endian; usnd swaps on Mac; different case in the names | read as is, case-insensitive names |
| Videos | PC Bink `.bik` 320×400 (1 audio track, or 5 for movies with speech: one per language, `portage_natif.md`, "Videos"); Mac MPEG-4/AAC `.mov`/`.mp4`, 7 multilingual videos as picture only + `_1.._5.mp3` + `.smil` | abstract video layer, logical name `xxx.bik` resolved according to the files present (FFmpeg reads Bink) |
| Texts | Windows-1252 in fix.lvl on both, no MacRoman | no conversion |
| `Mac Strings` | interface of the Zonic port (resource fork) | to be ignored |
| Configuration | PC `Ubi.ini` (`TexturesQuality`…); Mac emulated registry `Preferences Data` (XML) | file specific to the port |
| `drivers/themeprog.hxb/.hxc` | `.hxc` identical on Mac and PC (`Drivers` folder of the PC installer); `.hxb` (source and listing of the handler) on Mac only, useless to the game (verified on 2026-12-10, `son_banques.md`) | `.hxc` of either version |

File names differ in case (`Gamedatabin`/`GAMEDATABIN`): open files without regard to
case.

## Native loading (porting decision)

Structures are translated **once at load time**, from the file layout (32-bit pointers, order
detected above) to the native 64-bit layout. The byte swap is done in the same pass. No attempt is
made to keep the program under 4 GB.
