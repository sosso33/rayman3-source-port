# Format of the Rayman 3 saves (`.sav` files, Mac version 1.0.2)

*[Version française](../format_sauvegarde.md)*

Established from the code (`src/sav2/sav2.c`: `SAV2_fn_bSaveAllOnDisk`, `fn_vMyFinishWrite`, `SAV2_fn_bReadAllFromDisk`,
`SAV2_fn_bReadHeaderFromDisk`), the port's library (ZonicLib: `CByteSwap`), the port's byte-swap
templates (`include/r3_templates.json`) and the player's five saves. Tool: `tools/savetool.py` (`dump`,
`write`, `check`).

## Location and name

`<dossier des sauvegardes>\<nom>.sav` (`fn_szGetSaveGameDataPath`, format `"%s\\%s.sav"`); on Mac:
`~/Library/Preferences/UbiSoft/Rayman 3/Saved/`. The name is that of the game (`M2D_g_szPlayerGameName`, entered in the
menu): 9 characters at most (`SAV2_fn_bSaveAllOnDisk` refuses 10 or more), "ODI" if it is empty. The list of games
is built by `SAV2_fn_bActualizeExistingSave` (`*.sav`, names without extension).
Native port: `<R3_USER_DIR>/SaveGame/<nom>.sav`, same format as the Mac (the Mac files can be read there
as they are). The menu's entry grid has only 5 cells: the entered name is 5 characters at most.

## Layer 1: encryption and compression

```
+0   4 bytes    key ^ 0xA55AA55A, little-endian
+4   packets up to the end of the file
```

- **Key**: `rand() | 0x80018001` at each write (`rand` from the MSL: 15 bits; bits 0, 15, 16 and 31 are
  always set). The time is read (`GetLocalTime`) but not used.
- **Encryption**: before EACH byte written or read after the key (packet headers included), the key is rotated by
  29 bits to the left (3 to the right); the byte is combined by exclusive or with the low byte of the key.
- **Packets** (`fn_vMyFinishWrite`): a header byte `h` (encrypted), then
  - `h & 0x80` set: `h & 0x7f` data bytes, written **from last to first**;
  - otherwise: `h` zero bytes to insert (nothing follows).
  Writing strictly alternates a run of zero bytes and a run of non-zero bytes, starting with the zeros,
  127 bytes at most per packet (a longer run continues in a packet of the same kind); an empty run gives an
  empty packet (`00` or `80`). The file therefore always ends with an empty `80` packet. This splitting is
  deterministic: with the same key, the same content gives exactly the same file again.
- Reading decodes the whole file into a 1024-byte buffer that is **never enlarged** (bug: content of more than 1024
  bytes overflows the buffer; the game's saves decode to 510 bytes).

The functions `fn_vEncrypt`, `fn_vXorEncrypt`, `fn_vEncodeKey`, `fn_iAppendKey` (`src/ai_engine/menu.c`) are not used
for the file: they make the **end-of-game code** displayed to the player (`M2D_g_szEndCode`), from the
scores, the number of cages and the key `aForKeyAlgo[3]` of the header below.

## Layer 2: decoded content

```
+0     232 bytes    header SAV2_tdstHeader (fixed data, SAV2_g_stList.stFixed)
+232   36 bytes     game options tdstGameOptions (GAM_g_stOptions)
+268   declared fields, one after the other
       1 zero byte (end)
```

### Byte order

The Mac port **keeps the PC format**: all integers and reals are little-endian. It swaps the bytes
through ZonicLib's `CByteSwap` class (static methods, written `R3_ByteSwap…` in `src/platform/r3_port.h`):

| Function | Effect (disassembled in ZonicLib) |
|---|---|
| `ByteSwapDataBlock(p, taille, nombre)` (0x93ee0) | swaps in place `nombre` elements of `taille` bytes if `taille` is 2, 3, 4 or 8; nothing otherwise (size 1 included) |
| `fread(p, taille, nombre, f)` (0x94090) | `fread`, then `ByteSwapDataBlock(p, taille, nombre)`; returns the result of `fread` |
| `ApplyTemplate(p, gabarit, nombre, profondeur)` (0x94130) | swaps the fields of `nombre` structures according to a template (sequence of words: type, size, count of each field; see `tools/templates.py`); `profondeur` is used only for the library's log |

On a little-endian host these functions would do nothing. Exceptions specific to the Mac (the Mac and PC files are
therefore not always interchangeable):
- **vectors**: copied as they are, without a swap: big-endian in a file written on Mac;
- **names and strings of 2 or 4 bytes** (final zero included, so 1 or 3 characters): the macro that copies a value
  swaps values of 1, 2 or 4 bytes, strings included; these names are written backwards on Mac (and read back
  correctly by the Mac). No field of the game is concerned (names of 13, 17 and 11 characters).

### Header `SAV2_tdstHeader` (232 bytes; names from the port's template)

| Off. | Field | Type | Content (writing: `SAV2_fn_bSaveAllOnDisk`; reading: `SAV2_fn_vActualizeMenuOptionsAfterLoad`) |
|---|---|---|---|
| 0x00 | `aEnvValue[10]` | `{ulNbCage, ulScore}` u32 ×2 | number of cages and score per environment (`M2D_g_a_stEnvScore`); entry 0: total of entries 1 to 9 |
| 0x50 | `aForKeyAlgo[4]` | u32 ×4 | `M2D_g_a4_ulEndCodeInfo`: keys of the end-of-game code |
| 0x60 | `EndOfGameIsDone` | u32 | end of the game reached (`M2D_g_ulEndOfGame`) |
| 0x64 | `MaxIndCurrentEnv` | s32 | highest environment reached (`M2D_g_lMaxEnvNumber`) |
| 0x68 | `stMenuOptions` | `SAV2_MenuOptionHeader` (64 bytes): | |
| 0x68 | `fCenteringX`, `fCenteringY` | real ×2 | written as 0, reset to 0 on loading |
| 0x70 | `bWideScreen` | u8 | written as 0, reset to 0 on loading |
| 0x71 | `bVibration` | u8 | `SAV2_g_bVibrationsEnabled` |
| 0x72 | `bInversionHor` | u8 | `IPT_g_lPadInvertAxis1` |
| 0x73 | `bInversionVert` | u8 | `IPT_g_lPadInvertAxis0` |
| 0x74 | `aswRedefinedKey[13]` | u16 ×13 | redefined keys (DirectInput codes: 2e C, 39 Space, 1d Ctrl…) |
| 0x8e | `aswRedefinedPad[13]` | u16 ×13 | redefined gamepad buttons |
| 0xa8 | `ulWarnedUserAboutAutoSave` | u32 | player warned about the automatic save (`SAV2_g_ulWarnedUserAboutAutoSave`) |
| 0xac | `RevisitMode` | s32 | in revisit mode (`M2D_g_bInRevisitMode`) |
| 0xb0 | `RevisitEnvScore` | u32 | `M2D_g_ulInitRevisitScore` (read back into the revisit score and its initial value) |
| 0xb4 | `RevisitGlobalScore` | u32 | `M2D_g_ulInitTotalScore` (read back into the total score and its initial value) |
| 0xb8 | `RevisitEnvironment` | s32 | `M2D_g_ulRevisitEnvironmentNumber` (also read back into `M2D_g_lCurrentEnvNumber`) |
| 0xbc | `RevisitOriginEnvironment` | s32 | `M2D_g_ulRevisitOriginEnvironment` |
| 0xc0 | `szLevelName[20]` | text | **level loaded on resuming** (`GAM_g_szSaveLevelName`; `fn_vSpecificManageMenu2D` passes it to `GAM_fn_vAskToChangeLevel`) |
| 0xd4 | `szLevelNameAfterRevisit[20]` | text | `GAM_g_szPlayerGameName` |

In C: `SAV2_tdstFixedData` (= `SAV2_tdstHeader`), `src/sav2/sav2.h`.

### Options `tdstGameOptions` (36 bytes)

`ulDetails`, `ulScreenSize`, `ulPal60`, `ulScreenSizeLoad` (u32), then the volumes `s32VolumeSound`,
`s32VolumeVoice`, `s32VolumeMusic`, `s32VolumeAmbiance`, `s32VolumeMenu` (s32, 0 to 127). Copied into
`GAM_g_stOptions` on loading, volumes applied.

### Fields

Design variables declared by the AI of the levels (procedures 714 and following, `SAV2_fn_vDeclareAField`;
options as letters, `SAV2_fn_vFindGoodTypeAndOptionsFromString`: S/D saved or not, O/N persistent or not,
C/W/L/F/V/T byte, word, long, real, vector, text). Only the **persistent** fields (bit 0x20) are written, in
the order of the list `SAV2_g_stList`:

```
1 byte           size of the name, final zero included (0: end of the fields)
n bytes          name (swapped on Mac if 2 or 4 bytes)
1 byte           flags: bits 0-3 type, 0x10 saved (S or O), 0x20 persistent (O)
1 byte           number of values N
values           N = 1: one value; N > 1: N values
```

| Type | Code | Value on disk |
|---|---|---|
| byte | 1 | 1 byte |
| word | 2 | u16 little-endian |
| long | 3 | u32 little-endian |
| real | 4 | float little-endian |
| vector | 5 | 3 floats **without a swap** (big-endian on Mac); for N > 1, **N × 12 bytes per vector** (bug: each vector copies N × 12 bytes from its 12-byte block, and reading does the same) |
| text | 6 | 1 size byte (zero included), then the text (swapped on Mac if 2 or 4 bytes) |
| 0, 7-15 | | nothing |

On loading (`SAV2_fn_bReadAllFromDisk`), the persistent fields in memory are freed (the others reported by
`printf("\nVar name: %s")`), then each field of the file is redeclared (saved, persistent: flags
`type | 0x30`) and filled in.

The game's saves contain three fields: `save max life` (long, 40), `save current life` (long: health
points), `global save` (45 longs: 1,440 bits of game state, set by the AI; meaning not established).

## Progression

Environments (`aEnvValue`, `MaxIndCurrentEnv`, revisit) and first level of each (revisit table in the
code, 0x29d3a4); complete order of the game's levels: code table 0x29c33c.

| Env. | First level | Levels (game order) |
|---|---|---|
| 1 | `Intro_10` | intro_10, intro_15, intro_17, intro_20, menu_00, sk8_00 |
| 2 | `Wood_11` | wood_11, wood_10, wood_19, wood_50, menu_10, sk8_10 |
| 3 | `Swamp_60` | swamp_60, swamp_82, swamp_81, swamp_83, swamp_50, swamp_51 |
| 4 | `Moor_00` | moor_00, moor_30, moor_60, moor_19, menu_20, sk8_20 |
| 5 | `Knaar_10` | knaar_10, knaar_20, knaar_30, knaar_45, knaar_60, knaar_69, knaar_70, menu_30 |
| 6 | `Flash_20` | flash_20, flash_30, flash_10 |
| 7 | `Sea_10` | sea_10, mount_50, mount_4x |
| 8 | `Fact_40` | fact_40, fact_50, fact_55, fact_34, fact_22 |
| 9 | `Tower_10` | tower_10, tower_20, tower_30, tower_40, lept_15, staff, endgame |

The distribution of the levels between environments follows the order of the table and the first levels of the revisit
(assumed: the exact boundary is not read in the code). The environment number is changed by the AI
(`fn_vR3SetCurrentEnvNumber`): save K (resuming in `Wood_11`) still has `MaxIndCurrentEnv` = 1.

**Placing a game at another point** (e.g. 4th world): `savetool.py dump X.sav --json > x.json`, modify
`header.szLevelName` (`"Moor_00"`), `header.MaxIndCurrentEnv` (4), possibly the scores and cages of
environments 1 to 3 (`aEnvValue[1..3]`, total in `aEnvValue[0]`), then `savetool.py write x.json Y.sav`. The
level is loaded as is; but the state specific to the levels (powers, events seen: very probably the bits of
`global save`) is not established: for a consistent state, start from a save made at that place in the game, or
compare successive saves to identify the bits.

## Origin of a file (Mac or PC) and loading regardless

The files of the two versions differ only in the **vectors** (big-endian on Mac, little-endian on PC)
and the **names and texts of 2 or 4 bytes** (swapped on Mac). The game's real saves have only three
integer fields (`long`) with longer names: they have **the same bytes on Mac and on PC** and load on
either side without conversion.

For a file that did contain these values, the origin can be detected without practical ambiguity (`savetool.py origin`):
the file is decoded in both interpretations; if they give the same content, it is "common"; otherwise, the
wrong interpretation gives itself away by names or texts that are no longer C strings (leading zero, once
swapped) and vector reals that are huge, non-finite or denormalized. A port loader can therefore read
both formats: detect, then read according to the origin (`savetool.py dump --auto`), or convert the file
(`savetool.py convert ENTREE SORTIE --to mac|pc`, key kept). Verified on a synthetic save (vector,
one-character name, three-character text): Mac → PC → Mac gives exactly the same bytes again.
