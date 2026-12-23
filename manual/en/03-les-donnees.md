# 3. The data

*[Version française](../03-les-donnees.md)*

← [Contents](README.md) · previous: [Startup and frame loop](02-demarrage-et-trame.md) · next: [The AI](04-l-ia.md)

---

## In brief

A *Rayman 3* level is not a file that is "read" in the ordinary sense. It is a **photograph of the engine's
memory**: all the structures of the level, laid out as they were in memory when Ubisoft's tools produced it, with a
second file that says where the pointers are. Loading a level means copying this photograph into memory and correcting
the pointers so that they designate the new address. The game then follows the pointers; it reads almost nothing else.

This way of doing things poses two problems for the port:

* **pointers have doubled in size**. The photograph was taken on a 32-bit machine; a present-day computer stores its
  pointers on 64 bits. Any structure that contains a pointer no longer has the same shape;
* **byte order**. The Mac data are laid out for the PowerPC (most significant byte first), those of the PC for the
  x86 (least significant byte first). To read the Mac data on a present-day machine, each number must be swapped
  according to its size, and so the type of each byte must be known.

The project has written a **native loader** that does both at once, at load time. It leaves the large masses of data
without pointers (vertices, animations…) where they are, and copies only the structures that carry pointers, in their
64-bit form. It knows whether a pointer has been forgotten, because the second file lists them all. It produces, byte
for byte, the same memory image as a reference translator written in Python, on all the Mac and PC data. The PS Vita
console, for its part, has stayed at 32 bits: its pointers are the size of those in the file, but the same loader is
used there.

The Mac and PC data have the same layout, with one difference. The rest differs in content: the Mac levels were
rebuilt a few months after those of the PC. The sounds, however, are identical. The port runs on either installation,
without converting anything. The saves have their own format, encrypted and compressed, which the project can read and
rewrite to the exact byte.

## In detail

### `.lvl` and `.ptr`

According to `docs/en/donnees_jeu.md` (".lvl / .ptr format") and `docs/en/decompilation.md` ("Mac and PC data"):

* a `.lvl` begins with the number of external pointers (32-bit word), then contains the **zone**, read in one block.
  The loader walks through it with a cursor and the sizes of `PLD_g_stBinaryInfo`;
* a `.ptr` contains the number N of internal pointers, N entries of 8 bytes (target zone, offset of the word in the
  loaded zone; the loader adds the start of the target zone), then the external entries of 16 bytes (offset, zone of
  the pointer, target offset, target zone). Zones: 0 fix, 1 level, 2 and 3 transition. The entries are not sorted and
  their order differs between Mac and PC;
* the zone contains **tables of non-relocated offsets**, absent from the `.ptr`: sound event identifiers replaced in
  place by an address (`PLD_tduSoundEventSlot`). In 64 bits, these offsets change too;
* the header of a level: at +0 `ulFixChecksum`, compared with the checksum of the fix (never equal in the Mac levels,
  hence the message "level checksum doesn't match", without consequence; `docs/en/bugs_originaux.md`); signature 0x36c,
  0x1c3, 0xb2, version 2; date at +0x14; memory sizes at +0x3c; path at +0x48.

The **fix** (`fix.lvl`) carries what stays loaded for the whole game: Rayman, the menus, the inputs, the fonts; each
level has its own zone, and a **transition** zone (`transit.lvl`) carries the objects that pass from one level to the
next (`docs/en/portage_natif.md`, "native loader").

On Mac, the original's loader **swaps nothing**: `MNC_fn_pcLoadAreaWithAllocator` reads `.lvl` and `.ptr` as they are,
in native big-endian. A trial of the Mac executable with PC `.lvl/.ptr` files faulted during loading
(`docs/en/decompilation.md`).

### The zone is the living state of the game

The study of the loader (`docs/en/portage_natif.md`, "Native loader", 2026-12-09) compared relocated zones with
snapshots of the original's memory taken in rppc:

| Zone | Size | Pointers (.ptr) | Words later modified by the game |
|---|---|---|---|
| fix | 3.85 MB | 18,563 | 2,911 (0.29%) |
| intro_15 | 7.48 MB | 39,167 internal, 381 external | 10,820 (0.55%) |
| wood_11 | 6.44 MB | 41,071 internal, 321 external | 9,315 |

Relocation alone therefore reproduces the game's memory, apart from the small number of words that the game writes
afterwards (mostly hierarchy links). The **directory** read with the cursor makes up only 0.52% of the fix and 0.12%
of a level; less than 25 KB per zone are copied to globals; the rest, 99.5% of the fix and 99.9% of a level, is
**referenced in place** (same section).

Measurements without types, same section: pointers occupy 1.8 to 2.4% of the bytes; 84 to 88% of the bytes are in
ranges of at least 256 bytes without a pointer (vertices, indices, normals, texture coordinates, animation keys,
octrees); the part dense in structures makes up 12 to 16% of the bytes.

### Byte order

The Mac data are big-endian, the PC data little-endian. The detection is verified without exception on the 476 `.lvl`
and `.ptr` files of the two versions: the first non-zero word among the first two is small (less than 0x10000) in only
one of the two orders, that of the file (`docs/en/donnees_jeu.md`, "Byte order").

The conversion is **not** a word-by-word swap. About 30% of the words are not 32-bit words: 16- and 8-bit fields,
strings (`docs/en/donnees_jeu.md`; `docs/en/portage_natif.md` §3). On a little-endian host, the Mac data require swapping
each scalar according to its size, **including in the 85% of bulk**, and so knowing the type of the elements of each
array. The PC data require no swap on such a host; only the translation of the pointers remains
(`docs/en/portage_natif.md` §3).

The Mac swaps only the formats that stayed little-endian on both versions: `.cnt` archives, GF images, sound banks and
saves, through ZonicLib's `CByteSwap` class (`docs/en/portage_natif.md` §3; `docs/en/format_sauvegarde.md`).

### Mac and PC: same layout, different content

According to `docs/en/donnees_jeu.md` ("Content differences", "Cause of the level differences", analysis of 2026-12-08):

* same size for only 59 `.lvl` out of 123; different number of pointers in 46 `.ptr` out of 115;
* **a single layout difference**: in the header of each level, the path field at zone+0x48 occupies **1,024 bytes on
  Mac** (`_MAX_PATH` of Macdoze) against **260 on PC**, hence 764 more bytes from the header on. The executable's
  table of type sizes (`PLD_g_stBinaryInfo`) is identical in `Rayman3.exe` over its first 241 entries;
* all the rest is **content**: menus at 512 × 384 on Mac against 320 × 240 on PC; different texture fields (5 to 9
  against 1, "probably reduction levels"); rebuilt geometries (a mesh of `tower_30` of 380 KB against 224 KB); reals
  within 1 or 2 ULP; texts of `fix.lvl` rewritten for the Mac;
* on the 59 `transit.lvl` of the same size, 94.4% of the words are equal apart from byte order
  (`docs/en/decompilation.md`, figures called approximate by the document itself);
* **never mix** a fix from one version with the levels of the other.

One data bug is noted in each of the two versions (`docs/en/bugs_originaux.md`, "Game data"): the checksum of the
fix written in the Mac levels was never updated (the game displays a message and continues), and a collision element
of the PC `tower_30` has an edge list that is too short, which the Mac data, rebuilt, do not have.

### The other resources

`docs/en/donnees_jeu.md` ("Other resources"):

| Resource | Mac / PC |
|---|---|
| `.cnt` archives | same format, little-endian on both |
| textures | Mac `tex16.cnt`, `tex32.cnt` (2,451 entries); PC one archive per CD, `tex*_1.cnt` and `tex*_2.cnt`, 630 duplicates, 1,399 names; the Mac's 1,052 additional entries are not targeted by any level ("partial listing"). Of the 1,399 common ones, 1,289 are identical; 108 differ only under zero alpha, where the Mac extended the colors of the edge (`docs/en/xbox_2003.md` §3) |
| GF images | same format; 32 → 16-bit dithering redone (±1 to 2 levels) |
| sounds | identical byte for byte (chapter 9) |
| videos | PC Bink `.bik` 320×400; Mac MPEG-4/AAC, and 7 multilingual videos as picture only plus one `.mp3` per language and a `.smil` (chapter 7) |
| texts | Windows-1252 in `fix.lvl` on both |
| configuration | PC `Ubi.ini`; Mac emulated registry `Preferences Data` |

`vignette.cnt` has the same 16 files on both sides, with identical content once decrypted, but their order changes;
the XOR key depends on the rank, so the raw bytes differ. The file names differ in case: they must be opened without
taking it into account.

### The choice: translate at load time

The porting decision is written in `docs/en/donnees_jeu.md` ("Native loading"): the structures are translated **once at
load time**, from the layout of the file (32-bit pointers, detected order) to the native 64-bit layout, and the byte
swap is done in the same pass. No attempt is made to keep the program under 4 GB.

Three strategies were weighed (`docs/en/portage_natif.md` §4):

| | full translation | **hybrid (chosen)** | 32-bit handles |
|---|---|---|---|
| principle | native copy of each instance, bulk included | bulk left in the buffer; structures with pointers copied in native layout; "file offset → native address" table | zones in an arena of less than 4 GB, pointers as 32-bit offsets |
| game code | unchanged | unchanged | 1,338 fields to change, contrary to the decision |
| risk | badly bounded bulk | forgotten pointer, but detected by the `.ptr` | huge diff in `src/` |

The `.ptr` serves as a **completeness oracle**: each relocated word must fall in a pointer field of a typed instance,
and a pointer field is 0 or a relocated word. The only exception: 0xcdcdcdcd, uninitialized memory dumped as is, to be
translated to NULL (`docs/en/portage_natif.md` §2).

### The schema, then the C loader

The typing was built in three waves (`docs/en/portage_natif.md`, waves 17 to 19; `docs/en/decompilation.md`):

* **wave 17** (2026-12-09): type schema in `tools/loader/schema/*.py`, measured by `walk.py`. Each annotation cites
  the function that reads the field. Fix: 100% of its 18,563 pointers; 114 readable zones: 99.54% of 1,803,233
  pointers, no instance rejected;
* **wave 18** (2026-12-10): 123 zones (fix, 61 levels, 53 transitions with pointers, 8 without), 99.996% of the 1,821,796
  relocated pointers reached, no instance rejected; reference translator `translate.py` (fix and intro_15 to arm64,
  self-check without error). Native size: +29.5% for the fix, +20% for intro_15;
* **wave 19** (2026-12-10): C loader in `port/loader/`, standard C library only, 21 rules in C and tables generated by
  `tools/loader/gen_loader.py` (475 types, 1,453 fields, 177 annotations). **Image identical byte for byte** to that
  of `translate.py` on the 62 Mac zones and the 62 PC zones, under AddressSanitizer and UBSan. Times: fix ≈ 50 ms,
  intro_15 ≈ 90 ms.

The loader (`port/loader/r3_loader.h`) keeps the buffer of the zone, copies field by field into an arena each instance
whose native layout differs, and retargets all the relocated pointers through the table. A zone is usable only after
those it designates: the fix first, then the level and its transition together.

```
.lvl file (32 bits, detected order)            native memory (64 bits)
+-------------------------------+              +----------------------------+
| directory (read with cursor)  | -- copied -> | globals of the game        |
| structures with pointers      | -- copied -> | arena, native layout       |
| bulk: vertices, keys, octrees | -- kept ---> | buffer (swapped if Mac)    |
+-------------------------------+              +----------------------------+
.ptr: list of all relocated words      --> table offset → native address
```

The AI's **design variable** buffers are rearranged to their native size (alignment 8; `ulOffsetInDsgMem` and `ulSize`
rewritten), and the sound event identifiers of the non-relocated tables are replaced by the address of the event after
the banks are loaded (same document, waves 18 and 19).

### Connected to the game, then fixed by playing

At wave 20 (2026-12-10), the native game loads the fix and menumap with the C loader, runs in the game loop, and
reloads the level at the request of the scripts, without a crash (400 s under AddressSanitizer, 90 s without), on Mac
and PC data (`docs/en/portage_natif.md`, "Wave 20"). The batch of the same wave typed the last bytes: 100% of the
pointers reached on Mac and PC, 0 rejects.

Several defects appeared only by playing (same document, "First games played"):

* two arrays of the collision octree had no length in the schema; their untyped bytes were swapped by 4-byte words on
  the Mac data, hence a crash of the camera collision;
* the vector arrays of the design variables stored each real in its own 8-byte word, whereas the game reads three
  contiguous reals: yellow lums appeared in the sky of Intro_15. A defect common to all the vector arrays of all the
  levels;
* the names of the music marker slots are now copied as strings (chapter 9).

`ldrcompare` stays at 62/62 Mac and PC after these fixes (`git log`, commits `4c4b935`, `3667985`, `8f2a8a6`).

### Running the game on a PC installation

Since 2026-12-12, it is enough to designate the folder of a PC installation; nothing is copied, and no Mac file is
needed (`docs/en/portage_natif.md`, "PC data"):

* the Mac game opens a single texture archive, the PC has one per CD: when `X.cnt` is missing and `X_1.cnt` and
  `X_2.cnt` are there, `port/r3_cnt.c` presents a **merged virtual archive** (984 + 1,045 files combined into 1,399),
  whose table is built in memory and whose data are read in place;
* the lightmap `lightmap\lm.gf`, first noted as not found, is in these archives;
* the images are read like those of the Mac, without any additional swap;
* a missing Mac movie is replaced by the `.bik` of the same name (chapter 7);
* `drivers\themeprog.hxc` is missing without effect, and `Mac Strings` is empty on Mac too.

Verified on the title screen, Intro_15, Wood_10, Knaar_70, Sea_10 and Swamp_60, 40 s each (same section).

### The loader on PS Vita (32 bits)

The loader's tables also exist for ARMv7 (`port/loader/r3_loader_tables_armv7.c`). Run in the Vita3K emulator, it
produces the 62 Mac zones and the 62 PC zones identical byte for byte to the reference (`docs/en/portage_natif.md`,
"Vita port", 2026-12-13).

Two holes nevertheless appeared when launching the game, **invisible to this bench because the reference had the same
ones**: a structure with the same layout as the file was not copied, and the game read it with the pointer words of
the file (null texts, absurd list of families). Now every structure that contains a pointer is copied and translated
as in 64 bits, and each relocated word left in the buffer receives its native address there. Verified: 62/62 Mac zones
on ARMv7, arm64 unchanged (same document, "The game on Vita").

### The data packs

`tools/pack/r3pack.py` assembles a data folder from the player's copies, according to a profile: faithful, restored
(contributions from the 2003 Xbox), remaster (HD textures and movies) or `vita` (`docs/en/packs.md`,
`docs/en/pack_vita.md`). Three mechanisms affect the data:

* **the byte order of the levels** can be chosen. The converter swaps exactly the intervals that the reference
  translator swaps, plus the face counts of the octree, and adjusts the 764 bytes of the header. Three checks:
  identical native image, identical round trip, rereading without error; correct on the levels tried, then on the 59
  levels of the Vita pack;
* **the replacement textures** (`remplacements/tex32/…`) are picked up when sent to the driver, if they are larger and
  of the same proportions; the engine keeps the original sizes in its structures (`docs/en/portage_natif.md`,
  "Replacement textures from packs"; chapter 8);
* **the pack's settings** (`reglages_pack.ini`) are used only for the keys absent from the player's file, whose
  choices always prevail.

**The levels of the HD version** are taken whole, fix included, and are converted to the Mac layout (`--jeu=hd`,
experimental): the 59 levels convert and reread without error, and 10 trials in game ran without a crash. But the
texts are unreadable there and the characters' shadow is absent, for a small gain: 92% of the AI behaviors are
identical and the collision changes markedly only in a few levels. The recommendation is not to invest in it for now
(`docs/en/plan_ameliorations.md` §4.5; `docs/en/hd_niveaux.md`, "Summary").

### The saves

The format is established from the code (`src/sav2/sav2.c`), ZonicLib's `CByteSwap` class, the port's templates and
the player's five saves (`docs/en/format_sauvegarde.md`).

* **Location**: `<dossier des sauvegardes>\<nom>.sav`, on Mac `~/Library/Preferences/UbiSoft/Rayman 3/Saved/`; in the
  native build `<R3_USER_DIR>/SaveGame/<nom>.sav`, same format as the Mac. The name is at most 9 characters long for
  the code, but the menu's entry grid has only 5.
* **Layer 1**: a 4-byte key (`rand() | 0x80018001`, `rand` of the MSL library), then packets. Before each byte, the
  key rotates 29 bits to the left and the byte is combined by exclusive or with its low byte. The packets alternate
  ranges of zero bytes and ranges of data written from last to first, 127 bytes at most. The splitting is
  deterministic: same key, same content, same file.
* **Layer 2**: a `SAV2_tdstHeader` header of 232 bytes, the game options (36 bytes), then the declared fields, and a
  final zero byte.
* **Byte order**: the Mac port **keeps the PC format** (little-endian), except vectors, copied as is, and names of 2
  or 4 bytes. As the real saves have none of these fields, they have **the same bytes on Mac and on PC**.
* **Bug of the original**: the read decodes everything into a 1,024-byte buffer that is never enlarged; the game's
  saves decode to 510 bytes.

`tools/savetool.py` reads, rewrites (output identical to the byte if nothing is modified) and converts these files. A
trial in game of a generated save (level `Moor_00`, fourth environment) was listed, loaded and launched; the state
bits specific to the levels (powers, events seen, "very probably" those of `global save`) remain to be identified
(`docs/en/decompilation.md`, 2026-12-08).

In the native build, three 64-bit differences corrupted the written file (element size encoded as 24 bytes, type of an
AI parameter read at the 32-bit offset, options copied from a distinct 4-byte global); they are fixed, and
`savetool.py check` reproduces the file to the byte (`docs/en/portage_natif.md`, "Saves never written, load menu empty"). Saving
and loading were confirmed by playing on 2026-12-13 (same document, "Games played").

## Where it lives

| | |
|---|---|
| the findings | `docs/en/donnees_jeu.md`, `docs/en/portage_natif.md` ("Loading a level", "native loader" and waves 17 to 20, "PC data", "The game on Vita"), `docs/en/format_sauvegarde.md`, `docs/en/decompilation.md` ("Mac and PC data", "Structures") |
| the original's loading | `src/mnc/mnc.c`, `src/pld/` (`pld_load.c`, `pld_fix.c`), `src/fil/` (files, `.cnt`, GF, JPEG) |
| the native loader | `port/loader/` (`r3_loader.c`, `r3_loader_rules.c`, `r3_loader_tables_*.c`); its glue `port/glue/r3_zones.c` |
| the schema and the reference | `tools/loader/` (`schema/`, `walk.py`, `translate.py`, `gen_loader.py`, `ldrtest.c`, `ldrcompare.py`) |
| the PC data | `port/r3_cnt.c` (merged archives), `port/win32_files.c` |
| the packs | `docs/en/packs.md`, `docs/en/pack_vita.md`, `docs/en/hd_niveaux.md`, `tools/pack/` (`r3pack.py`, `niveaux.py`, `carte_ordre.py`, `niveaux_hd.py`, `gfio.py`), `tools/loader/hd_to_mac.py` |
| the data tools | `tools/donnees/` (`lvl.py`, `lvl_align.py`, `cnt.py`, `gf.py`), `tools/cmp_data.py`, `tools/cmp_struct.py`, `tools/cmp_resync.py` |
| the Mac port's structures | `include/r3_templates.h`, `tools/templates.py` |
| the saves | `src/sav2/`, `tools/savetool.py` |

## What is not established

* **The large Mac and PC levels could not be realigned** by `tools/cmp_resync.py` ("to be resumed",
  `docs/en/decompilation.md`).
* **`GLI_BIG_GLOBALS->ulUnknown5a594`**: pointer or value, "to be established" (`docs/en/portage_natif.md`, listing of
  `PLD_fn_vLoadLevel`, point 3).
* **The native loader has only one transition zone at a time**, and the restoration of the external pointers is done
  without the original's range test ("Wave 20", open problems).
* **The texture field "5 to 9 against 1"** between Mac and PC levels: `docs/en/donnees_jeu.md` sees in it "probably
  reduction levels", but `docs/en/xbox_2003.md` §3 finds the same reductions in the archives of both versions (2
  exceptions). The role of the field is therefore not established.
* **The HD levels**: fonts and text handles, edge lists of the shadows, AI procedures specific to HD and requested
  sounds remain to be handled (`docs/en/packs.md`, "HD level set").
* **The count of external pointers written in the fix** was corrected by the document itself: the study said 321 to
  381, wave 18 counts 32 (`docs/en/portage_natif.md` §1).
* **The state bits of the levels in a save** are not identified; the boundary of the levels between environments is
  "assumed" (`docs/en/format_sauvegarde.md`, "Progression").
* **The points to verify in the 64-bit inventory**: compressed indices of the octrees (same stream on PC?), rereading
  of `MNC_g_ulLastChecksum`, signedness of `char` in CodeWarrior (`docs/en/portage_natif.md`, "To be checked").
* **The additional entries of the Mac textures** are not targeted by any level according to a **partial** listing.
