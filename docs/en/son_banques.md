# Sound: format of the banks (usnd / Hxaudio), codecs, events, themes (study of 2026-12-10)

*[Version française](../son_banques.md)*

**Goal.** Describe the sound data precisely enough to write the audio backend planned behind
`port/sound/r3_sound.h` (see `docs/en/son_usnd.md` for the layer seen by the game). What is written here is proven
by the reference reader `tools/sound/hxread.py` on **all** the banks, and, for the codec, by reading
the usnd code in the Mac fragment (`tools/disas.py`, `mac/Rayman 3.c`) then by emulating that code.

**Summary.**
- `.hxc` container: objects serialized one after another, then an `INDX` index at the end of the file. Everything is little-endian,
  and the files are identical on Mac and PC (usnd swaps the bytes when reading on Mac).
- 61,613 objects in 63 banks. All are split and all their links resolve. 98.7% are understood field
  by field; the rest are the 804 theme programs (bytecode) and one actor.
- The sound itself is **outside the banks**, in two files of RIFFs placed end to end:
  - `Data.hos`: 16-bit PCM, loaded into memory;
  - `Data.hst`: 4-bit "Ubi ADPCM", read as a stream. It is a modified G.721 (class `TAdpcm` of usnd).
- The 7,513 distinct sounds decode, that is 8.4 h of sound. The decoder is **bit-for-bit identical** to the emulated
  original code, and it recovers the encoder state stored in 99.5% of the frame headers.
- Events: there are only two types in the data, "play" (9,969) and "stop" (706). The targeted
  resource is a sound, a random draw, a switch (ground material) or a theme program.
- Musical themes: a **program** compiled for a small usnd virtual machine. We have the complete source of the
  theme manager, and even its compiled listing with the names of the opcodes (`drivers/themeprog.hxb`).

## 1. Inventory

Folder `GAMEDATABIN/World/Sound/`. The names must be opened case-insensitively: `Data.hst` on disk,
`DATA.HST` in the banks, `..\DATA.HST` in `TRANS/`, lower case on PC.

| File | Number | Size | Content |
|---|---|---|---|
| `<NIVEAU>.HXC` | 60 (58 levels, `FIXE`, and `SK8_00`/`SK8_20` identical) | 19 MB in all (10 KB to 870 KB) | bank: events, sound descriptions, randoms, switches, programs |
| `<NIVEAU>.BNH` | 60 | 3.2 MB | text manifest of the bank (see §2.6); **useless to the game** |
| `TRANS/SWAMP_60.HXC`, `TRANS/SWAMP_83.HXC` (+ `.BNH`) | 2 | 12 KB, 3 KB | transition banks (sounds that survive the level change) |
| `Data.hst` | 1 | 510 MB | 5,696 Ubi ADPCM "WAVE" RIFFs placed end to end (stream) |
| `Data.hos` | 1 | 41.7 MB | 1,817 16-bit PCM RIFFs placed end to end (memory) |
| `Data/drivers/themeprog.hxc` | 1 | 3 KB | theme manager: program and actor "Themeactor" |
| `Data/drivers/themeprog.hxb` | 1 | 32 KB | "editor" version of the same: **source** of the script and compiled listing (§4.3) |

The levels `BONUSTXT` and `ENDGAME` have no bank. The `.hxc`, `.bnh`, `.hst` and `.hos` banks are
byte-for-byte identical on PC (verified: `cmp`).

### What is loaded, and when

The game passes **logical names** to usnd. `SND_fn_bLoadBank(nom)` (0x1de750) looks for `nom.hxc` in the data
folders, in this order: `<option>` or the current folder, then `<données>BIN\World\Sound\`. If the file is
there, it is put in a waiting list; otherwise the function writes "Can't find the '%s' bank !" and returns 0, with no
other effect. `SND_fn_vFinishLoad(groupe)` then loads the whole waiting list under the group name (a
`CBankDesc`) and stores in it each `CEventResData` read. `SND_fn_bUnloadBank(groupe)` undoes the group, empties the
loader's caches and forgets the theme.

A variant, `nom.bnh`, exists in the code but is used only if an internal setting is false. It reads the
text manifest: it is an editor mode.

| Moment (game code) | `LoadBank` | `FinishLoad` | Actual file |
|---|---|---|---|
| Loading of the fix (`pld_fix.c`) | `fixe` | `fixe` | `FIXE.HXC` |
| Loading of a level (`pld_load.c`) | `trans\<niveau>` | `transit1` or `transit2` (transition block) | `TRANS/<NIVEAU>.HXC`, only for SWAMP_60 and SWAMP_83 |
| same | `<niveau>` | — | `<NIVEAU>.HXC` |
| same, families loaded (`PLD_fn_vLoadFamiliesAndActors`) | `"%d"` (family no.) | — | **no** file: no effect |
| same, "load bank" actors | `"I%d"` (perso no.) | `GAME` | **no** file: no effect |
| AI procedures 781 / 782 | text from the script | — | depends on the text (not read out) |
| Unloadings (`pld.c`) | — | `UnloadBank("GAME")`, `("fixe")`, `("transitN")`, `("I%d")` | — |
| Initialization of usnd | `drivers\themeprog.hxc` (string observed in the code, next to `themeprog.hxb`) | — | always loaded |

**Consequence for the backend:**
- the family and actor banks of the old versions were merged into the level bank;
- a name that cannot be found must be ignored silently;
- a level event can also exist in `FIXE`: 493 cases, under the same identifier and with the same
  bytes. The identifier is global. An "identifier → object" table common to all the loaded groups is enough,
  with a reference counter per group for unloading.

## 2. `.hxc` container

### 2.1 Layout

```
+0      u32  offset of the index (= end of the objects)
+4      objects, one after another, without padding (verified: they cover exactly [4, index[)
index   "INDX"  u32 version (= 2)  u32 count
        entry × count:
          str   class                        (str = u32 length + bytes, without a final zero)
          uuid  identifier                   (uuid = CUUID: u32 "high", u32 "low")
          u32   offset of the object, u32 size
          u32   reserved (= 0 everywhere)
          u32   n links,   uuid × n          (referenced objects: resource of an event, elements…)
          u32   n languages, { 4cc language (bytes swapped: "  ed" = "de  "), u32 k, uuid × k } × n
end of file right after the index (verified on the 63 banks)
```

Each object starts with `str classe` and `uuid`, which repeat the index (verified). Then come the fields of
the class, read by the class's `fv_vReadFromFlow`.

**Identifiers (`CUUID`).**
- High word 1: event, the one carried by the game data and requested by `SND_fn_pstGetBlockEventFromId`.
- High word 3: resource (sound, random, switch, program).
- The low word is `groupe << 16 | rang`. FIXE has 14 groups (0x0b = Rayman…). The same low word is used for an event
  and for a resource (1,087 cases): the key is therefore the pair.
- The data of a sound (`CPCWaveFileIdObj`) have a random-looking 64-bit identifier (`5b1d61cc:13981ec2`).

The same identifier always has the same content in all the banks. The 23 exceptions differ only by the
path `..\DATA.HST` of the `TRANS/` banks.

### 2.2 Classes present (all banks)

| Class | Number | Role |
|---|---|---|
| `CPCWaveFileIdObj` | 31,049 (7,513 distinct) | data of a sound: RIFF header and location in `Data.hst` / `Data.hos` |
| `CPCWavResData` | 17,281 | "sound": volume, flags (loop…), link to its data (or one per language) |
| `CEventResData` | 10,675 | event: type, resource, random variation, semaphore |
| `CRandomResData` | 1,729 | weighted draw among resources (with a share of silence) |
| `CProgramResData` | 804 | program of the virtual machine: musical themes, theme manager |
| `CSwitchResData` | 74 | choice by switch value (ground material) |
| `CActorResData` | 1 | `Themeactor` (`themeprog.hxc`): actor that carries the theme manager |

### 2.3 Fields per class (after `str classe`, `uuid`)

The offsets in `+0x..` are those of the object in memory, when the code shows them.

**`CEventResData`** (version 2). Reader: `fv_vReadFromFlow__Q24usnd13CEventResData` (0x254200).

| Field | Type | Memory | Values, meaning |
|---|---|---|---|
| version | u32 | +0x10 | 2; name present if > 1 |
| name | str | +0x14 | `Play_RSb_Helico01`, `Stop_…` |
| type | u32 | +0x28 `lType` | 0 play (9,969), 1 stop (706). Types 2 to 6 never appear. |
| resource | uuid | +0x2c `stResData` | kind 3 |
| randomness | f32 | +0x18 | 0, 0.05, 0.1, 0.2… `mfn_bPlay` (0x1e4aa0) draws `1 + aléa × (2·rand() − 32767) / 32767` (at least 1e-7) and passes it to the resource: it is a playback factor, no doubt the pitch. The names in `…r_` use it. |
| semaphore | f32 | +0x1c `xSemaphore` | 0: none (7,437 "play" events). Otherwise, exclusion group no.: 7 = voices (2,132 `VO…` events), 10 = jingles and power music (365, of which 320 programs), 2 to 4 = timers, 5, 8, 9, 11, 12 = isolated loops (propeller, wings…). Isolated value: 273 (one program). |
| f20, f24 | f32 | +0x20, +0x24 | 1.0 everywhere |

**`CPCWavResData`** (version 3). Reader: `fv_vReadFromFlow__Q24usnd11CWavResData`.

| Field | Type | Memory | Values, meaning |
|---|---|---|---|
| version, name | u32, str | +0x10, +0x14 | `RSb_Helico01` |
| volume | f32 | +0x18 | in dB: 0 (median), down to −10 for 99% of the sounds, −100 (mute) at the lowest |
| f38 | f32 | +0x38 | 0.5 everywhere |
| f1c | f32 | +0x1c | 1.0 everywhere |
| flags | u8 | +0x3c | see below |
| data | uuid | +0x20 | `CPCWaveFileIdObj` (default sound) |
| if flags & 2 | u32 n, { 4cc, uuid } × n | +0x28, table `smap` | one file per language: de, en, es, fr, it (3,442 sounds, always all 5); choice by `CLanguageMng::f_uiGetCurrentLanguage` |

The flags, by bit:
- **1 = loop**. Proof: 531 of the 579 looping sounds are targeted by a "stop" event, against 81 of the
  16,702 others. Their names carry a `b` (`RSb_`, `ARb_WindBig`).
- **2 = multilingual**: the reader then reads the language table.
- **4**: meaning not established.
- **8**: the 3D volume (attenuation by distance) applies to the sound; without it, the sound is never attenuated
  (`CWavResObj::f_vSet2DParams`, 0x26cd30, same test on PC; established on 2026-12-11, `docs/en/portage_natif.md`,
  "Cinematic voice silent at a distance": the `VD_` lines in 0x16 or 0x6 are not attenuated).
- **0x10**: the panning applies to the sound (same function); set to 1 by default for old versions.
- **0x20**: the 3D pitch (Doppler, `C2DParams[1]`) applies to the sound (same function); the PC applies it
  unconditionally (read on 2026-12-11, §9).

Frequent values: 0x1c (11,464), 0x1e (2,698), 0x14, 0x16, 0x1d…

**`CRandomResData`** (version 1).
- Fields: u32 version, **f32** (0, or −3.04 in 83 objects: no doubt a volume in dB), f32 share of silence,
  u32 n, then n pairs { f32 weight, uuid }.
- The weights and the share of silence add up to 1 within 0.01, in 1,635 objects out of 1,729.
- The same resource can appear twice.

**`CSwitchResData`** (version 1).
- Fields: u32 version, u32 (0), u32 switch no., u32 default value, u32 n, then n pairs
  { u32 value, uuid }.
- The switch is always 1 (sound material); 35 or 36 values, default 33, 1, 4 or 35.
- The value comes from object callback no. 8 (`fn_s32ObjectTypeAnimationSwitch`): `mfn_bPlay` reads `SND_fn_vSetSwitchMaterial`
  or the callback, then `f_poCreateResObjForValue`. This is already `R3SND_PlayDesc.lSwitch`.

**`CPCWaveFileIdObj`** (version 3). Reader: `fv_vReadFromFlow__Q24usnd14CWaveFileIdObj`.
- Fields: u32 version, f32 volume in dB (0, −3.03 or −4.07; clamped by a constant of the code), u8 flags.
- Bit 0 = **external data**. It is set everywhere. The file then follows, as a `str`: `DATA.HOS`, `DATA.HST` or
  `..\DATA.HST`.
- Bit 1 = **stream**. It is set on all the sounds of `Data.hst` and on none of `Data.hos`.
- Then comes a **complete RIFF WAVE without data**, with its chunks:
  - `fmt `: codec 1 = PCM, or 2 = **Ubi ADPCM** (and not MS ADPCM despite the number); channels; frequency. The rest
    describes the output in 16-bit PCM.
  - `datx`: u32 size and u32 offset of the `data` chunk in the external file; it points to the useful
    bytes.
  - `ump3`: present for ADPCM, it is (0, samples per channel).
  - `cue ` and `LIST`/`adtl`: markers (§3.3).

**`CProgramResData`** (version 9) and **`CActorResData`** (version 2): see §4.3.

### 2.4 External data

`Data.hst` and `Data.hos` are RIFFs placed end to end. Each `datx` points to the `data` chunk of one of these RIFFs:
we check that the `RIFF` always starts 0x2c bytes earlier (`fmt ` then `data`; any markers
follow the data), in the 7,513 cases, and that the sounds cover the whole file. The backend does not need to read these RIFF headers: `fmt `, `datx` and the markers are in the
bank.

| File | Sounds | Formats (channels, Hz) | Duration |
|---|---|---|---|
| `Data.hos` | 1,817 | 16-bit little-endian PCM: mono 11,025 (1,783), mono 22,050 (25), stereo 11,025 / 22,050 (8), mono 44,100 (1) | 30 min |
| `Data.hst` | 5,696 | 4-bit Ubi ADPCM: mono 22,050 (3,734), stereo 22,050 (1,919), mono 11,025 (38), mono 44,100 (5) | 476 min |

In PCM, the byte order is checked as follows: the energy of the first difference, relative to that of the signal,
has a median of 0.42 if read as little-endian, and 1.98 if read the other way round. White noise gives 2.

### 2.5 Byte order

Everything is **little-endian**, including the words of the ADPCM stream. The Mac swaps the bytes when reading:
`CFlowContextManager::f_bGetSwapWhenReading`, `ApplyTemplate`, `_USwapBlock32`.

### 2.6 `.bnh` manifest

One line per named event or resource (kinds 1 and 3), for example:
`cuuid( 0x00000001, 0x000b0000 ) * fixe yes * level  no * transition  no * file Play_RSb_Helico01`.
- The identifiers are all in the `.hxc` (verified).
- The flags tell which group the bank belongs to: `fixe` for FIXE, `level` for the levels,
  `transition` for TRANS.

The game does not use it: see the `.bnh` mode in §1.

## 3. Codecs

### 3.1 PCM (`Data.hos`)

Signed, 16 bits, little-endian, interleaved. The number of samples is size / (2 × channels). The sizes are
all consistent.

### 3.2 4-bit Ubi ADPCM (`Data.hst`, class `TAdpcm`)

Code reviewed:
- `GetDataSample__6TAdpcm` (0x20e680): frames, headers, position;
- `Decoder__6TAdpcm` (0x20f900): subframe, stereo;
- `unpack_input_mac` (0x210220) and `unpack_input` (0x2107b0): codes;
- `my_g721_dec_mac_nonASM` (0x210370): one code gives one sample.

Tables in the data, from +0x1b278 to +0x1b538.

**`data` chunk:**

```
header 48 bytes (u32 ×12):
  +0x00 signature = 8          +0x04 number of int16 values (samples × channels)
  +0x08 number of subframes    +0x0c codes of the last subframe
  +0x10 codes per subframe (1536, all channels)     +0x14 subframes per frame (2)
  +0x18 not read (garbage)     +0x1c 1 = mid/side stereo (M/S)
  +0x20 0                      +0x24 bits per code (4)
  +0x28 mode (1: 4-bit G.721; 2: 6-bit variant ADPCM_fast_dec, absent from the data)
  +0x2c channels (1 or 2; the code accepts 4 and 6)
then, for each frame:
  channel header 52 bytes × channels   (encoder state: s32 pas (step), s32 sez1, s32 sez2, s16 a1, s16 a2, 2×s16,
                                        s16 b[4], s16 sr1, s16 sr2, 2×s16, s16 dq[5], s16; +0 is 2)
  subframes (×2): codes × 4 / 8 bytes + 1 spare byte
size = 48 + frames × 52 × channels + Σ (codes × 4 / 8 + 1)
  (equal to the chunk for 5,675 sounds; the 21 others, very short, have extra padding)
```

**Codes.**
- The subframe is read as little-endian 32-bit words, from the most significant bit: the 1st code is the high
  nibble of byte +3.
- An incomplete last word of r bytes is taken from the r most significant bytes of the 4-byte word that starts there.
  The following bytes are read as they are: they give the last code when the number of codes is odd, and
  that is what the spare byte is for.
- In stereo, the codes alternate channel 0, channel 1.

**Sample** (`my_g721_dec`, state of 52 bytes, `d = code − 7`):

```
se  = (a1·sr1 + a2·sr2) >> 10            sez = (Σ b[i]·dq[i], i<4) >> 10
y   = pas + PAS[|d|]   e = y >> 8        dq = e>0 ? ±((MANT[(y−(e<<8))>>3] << e) >> 10) : 0   (sign of d)
sr  = sez + dq + se                      → output (truncated to 16 bits)
pas = clamp((246·pas + ADAPT[|d|]) >> 8, 271, 2560)
p = dq + sez ; shifts: dq[4..1] ← dq[3..0], dq[0] ← dq ; sr2 ← sr1 ; sr1 ← sr
if p ≠ 0:  a1 = (255·a1 + 3072·sg(p)·sg(dq[1]+sez1)) >> 8
           a2 = (254·a2 + 2·(1024·sg(p)·sg(dq[2]+sez2) − sg(dq[1]+sez1)·f(a1)·sg(dq[0]+sez))) >> 8,  f(a1)=clamp(4·a1,±2048)
else       a1 = 255·a1 >> 8, a2 = 254·a2 >> 8
a2 = clamp(a2, ±768) ; a1 = min(a1, 960 − a2)  (the lower bound of the original code has no effect: a2 < a2 − 960)
b[k] = clamp(255·b[k] + 2048·sg(dq[0])·sg(dq[k+1]), int16) >> 8 ;  sez2 ← sez1 ← sez ;  sg(0) = +1
PAS   = {−1e8, 8, 269, 425, 545, 645, 745, 850, −1536}     (|d| = 8 overflows into the next table)
ADAPT = {−1536, 2314, 5243, 8192, 14336, 25354, 45445, 143626, −1e8}
MANT  = {1024, 1031, 1053, … 2007} (33 values, ≈ 1024·2^(i/32))
```

**Frames.**
- The state is loaded only from the **first** frame header (flag +121 of `TAdpcm`). The following headers are
  read then ignored, except after a `SetPosSmp`, that is a repositioning: they are resume points.
- The 1st sample of each channel is replaced by the word +8 of its first header, which is 0 in practice.

**Stereo.**
- With +0x1c = 1 (all the stereo sounds): L = sat(M + S), R = sat(M − S). M is decoded channel 0, S channel 1.
- The L/R order is deduced from the "little-endian" form of the words; on Mac, the pairs of int16 go through
  32-bit words, which has not been followed.

**Proofs.**
1. **Emulation of the original code** (unicorn, `tools/pefemu.py`):
   - `my_g721_dec_mac_nonASM`: 3,072 real codes and 20,000 random states give bit-for-bit identical output and
     state;
   - `unpack_input_mac`: 300 buffers of sizes 1 to 1,536 codes, all remainders, identical unpacking.
   The scripts are in the scratchpad of the study; `tools/pefemu.py` is enough to redo them.
2. **Encoder state.**
   - The encoder stored its state at the start of each frame. The decoder, in continuous reading, recovers this state bit for
     bit for 517,989 of the 520,355 following headers, that is 99.55%.
   - The 2,366 others (in 831 sounds) differ by a few units on a1, a2, sr1 and sr2, then the state realigns.
     It is a discrepancy of the encoder: the game's code, emulated, gives the same result as the decoder.
   - With a wrong nibble or byte order, **all** the headers differ.
3. **Consistency.**
   - The 5,696 sounds give exactly the number of values of the header and of `ump3`.
   - Saturation: 499 samples out of 956 million are at ±32,767.
   - Median peak: 26,300.
   - Energy of the first difference relative to the energy: median 0.135, 99th percentile 0.66. White noise
     gives 2, so the spectrum is indeed that of real sounds, with little treble.
   - A known theme: the parts of `BALLMAP` (`MV_Rm_01SnipeA`…) are stereo sounds of 8 to 17 s.
4. **The two implementations agree**: the C (`tools/sound/ubiadpcm.c`) and the Python (`hxread.py`) give
   the same values on 85 sounds out of 85.

### 3.3 Markers

They are in the `cue ` and `LIST`/`adtl` chunks of the RIFF carried by the bank: position in samples and
`labl` label.
- **Dialogues** (`VD_…`, 1,798 sounds): labels `A` to `F` placed along the sentence. These are the phonemes that
  the game reads in `SND_g_cLastMarker` to **synchronize the lips** (`lips_v7.c`).
- **Music** (`MG_…`, 1,407 sounds): labels `1` and `2`, and a few names (`Mback001`). These are the musical
  markers that the theme manager passes on through `hOnMarker` → `sMarker`.

## 4. Events, resources, theme

### 4.1 Resolution chain

```
game data: event identifier (kind 1)
  → SND_fn_pstGetBlockEventFromId → CEventResData (type, semaphore, randomness)
    → resource (kind 3):
        CPCWavResData   → (language) → CPCWaveFileIdObj → Data.hos (PCM, memory) | Data.hst (ADPCM, stream)
        CRandomResData  → weighted draw (or silence) → one resource
        CSwitchResData  → value of switch 1 (material) → one resource
        CProgramResData → theme: program launched on the theme manager (§4.3)
```

Targets of the 10,675 events: 8,037 sounds, 1,785 randoms, 779 programs, 74 switches. A "stop" targets
the same resource as the corresponding "play". **`mfn_bPlay` (0x1e4aa0):**
- refuses if `fn_bIsResourcesAllowed` says no;
- resolves a switch;
- creates a playback object (`CResObj`) that it chains to the channel;
- applies the randomness;
- type 6, "play the event designated by the game", is handled but absent from the data.

**Naming conventions** (useful for debugging, not for the backend):
- `Play_`/`Stop_` + family;
- `RS` Rayman sound, `VO` voice, `VD` dialogue, `MJ` jingle, `MV`/`MB`/`MS`/`MF` music, `A*` ambiences;
- mode letter: `b` loop, `r` random, `t` theme, `s` switch.

### 4.2 What the backend must return for `R3SND_GetEventInfo`

- `lType`: the type field.
- `xSemaphore`: the field +0x1c.
- `ulResId`: the low word of the resource, which is unique within kind 3.
- `bLoop`: flag 1 (bit 0) for a sound. For a random or a switch, it depends on the element drawn.
- `bIsTheme`: the resource is a program that contains the `OnIsTheme` handler. This is the case of the 803
  level programs (804 programs in all: these 803 and the manager of `themeprog.hxc`).

### 4.3 Musical themes: programs and manager

**The usnd virtual machine.**
- A `CProgramResData` (version 9) contains:
  - a header of 26 words: sizes, sections `Init`/`Destroy`/`PreDestr`, number of handlers, size of the
    globals…
  - **bytecode**;
  - a string table: names of the handlers called or provided.
- Instruction: u16 opcode, then operands; each operand is a u16 kind followed by its payload. Kinds:
  - 7: global variable of the program, u32 offset;
  - 1: integer literal;
  - 2: float literal;
  - 4: boolean literal;
  - 17: handler pointer;
  - 0x45: **uuid literal** of a resource, which is how a theme designates its parts.
- `themeprog.hxb` gives the compiled listing `BinOutput` of the manager. Examples of opcodes:
  - 3 `Jmp`, 5 `JmpFalse`;
  - 16 `AssignInt`, 18 `AssignFloat`, 95 `AssignObj`, 98 `AssignBool`, 100 `AssignNULLObj`;
  - 25 `MulFloat`, 28 `SubFloat`, 31 `DivFloat`, 33 `EqInt`, 35 `EqFloat`, 145 `EqBool`, 147 and 148 `EqNullObj`;
  - 71 `PushInt`, 73 `PushFloat`, 77 `PushHandlerPtr`, 78 `PushObj`, 150 `PushRef`;
  - 99 `ProgHdlrCall`, 109 `HdlrCall`, 110 `MethodCall`, 135 `RetHdlr`;
  - 112 `Int2Float`, 122 `IncFloat`, 129 `AddSPImm`, 130 `SubSPImm`, 131 `StoreBPImm`.
  There are about forty of them, and the number of each instruction is that of the listing.

**The theme manager** (`drivers/themeprog.hxc`). The source is in `themeprog.hxb`, next to the listing (about
300 lines, in clear text).
- The actor `Themeactor` carries two variables: `oThemeManager` (Program) and `sMarker` (string, initial value
  `"Toto"`).
- A theme being played calls `oThemeManager.SetNewTheme(this)`. The manager proceeds as follows:
  - it asks the theme for `GetNextPart(out Wave, out int transition)` (0: fade, 1: end of part),
    `GetThemeVolume` and `GetFadeLength` (in tenths of a second);
  - it plays the part with `SetEndNotif(OnEndPart)` and `SetAllSyncMarkers(hOnMarker)`;
  - at the end of a part, `DoTransition` chains the next one;
  - to change theme in fade mode, a 100 ms timer (`iSetTimer`) lowers the volume by
    `(5/n · pas)²` dB down to −25 dB, then the theme changes;
  - `OnStop` plays the outro part (`GetOutroPart`) if it exists, otherwise it stops;
  - `ReInit` cuts everything;
  - a marker encountered writes its name into `sMarker`.
- Sound object methods that the VM must provide: `Play`, `Stop`, `Pause`, `SetVolume`, `SetEndNotif`,
  `SetAllSyncMarkers`, `DoTransition` (gapless chaining); and on `this`: `iSetTimer`, `KillTimer`.

**The 803 level themes** (803 programs spread over 59 banks, 264 distinct themes: the same theme is
copied into each bank that uses it; recounted on 2026-12-12 with `hxread.py`) mostly come from
**one template**: 664 programs follow it exactly, 97 are a 661-byte variant of it (a single part,
no part data in the body), and 42 are written by hand, from 3 to 18 KB (Intro_10 to Intro_20, Sk8_00 to
Sk8_20, Menu_00, Staff, Tower_40; for example `Play_MIt_Mur_01Flight`, below). The template:
- same strings: `OnIsTheme`, `GetThemeVolume`, `GetFadeLength`, `GetNextPart`, `GetOutroPart`, `OnStop`,
  `oThemeManager`, `SetNewTheme`;
- the size depends only on the number of parts: 809 bytes for 1 or 2 parts, then 148 more bytes per
  part (3,029 bytes for 17 parts);
- from one program to another of the same size, only the uuids of the parts change (at most 7 variable bytes for
  1 part), and one parameter byte (on the one-part themes: 1 in 387 cases, 0 in 27). It is no
  doubt the transition type.
- The parts are the links of the index (`CPCWavResData` objects, and 4 times a random).

The flow of `GetNextPart` for several parts has not been read by hand: the virtual machine of the SDL3 backend
executes the bytecode as is (the 803 programs, including the 42 written by hand), which makes reading it unnecessary.


**SDL3 backend (2026-12-10)**: it reproduces this manager. Only one theme is audible. A theme requested while
another is playing waits, silent but in progress for the game. Depending on the transition of the current part: fade (OnTimer:
100 ms × (GetFadeLength + 1), volume − (5/n·(j−1))² dB, then stop and start of the new one) or takeover at the end of the
part (OnEndPart, gapless). A theme that was waiting is replaced by the next one. Stopping the waiting theme or the
audible theme stops the audible one (OnStop). GetThemeVolume gives the volume of the theme. Markers: done (sMarker). **Outro part (2026-12-11)**:
`GetOutroPart` is empty (AssignNULLObj) in 795 of the 803 themes; 8 themes (Ship_Map, Swamp_60) create an outro.
When the audible theme is stopped, as in `OnStop`/`OnOutro`/`OnEndOutro` of themeprog: the theme is finished for the game, its
current part runs to its end, the outro follows without a gap, then the voice ends; a theme requested during the outro
waits for its end. Verified with tools/sound/sndtest.c (Swamp_60, 0x000a0024: silence 7.1 s after the stop). General pause of the game (`SND_fn_vPauseSound`: pause menu, loss of
focus) during the outro: the outro continues. The pause goes through the actors' instances (`r3snd_bExecuteExtra`),
and the theme's instance disappeared at the stop; in the original too, the outro belongs to the theme manager
and not to an actor, so nothing indicates that it was paused there: left as is (8 themes, a few
seconds). Example: `Play_MIt_Mur_01Flight` (program of 4,405 bytes, outside the template) chains 27 states then
returns to state 2; it never ends on its own.
## 5. Reference reader: `tools/sound/hxread.py`

```
tools/sound/hxread.py liste FIXE [--tout]          index and objects
tools/sound/hxread.py evenements BALLMAP           events and their resolution chain
tools/sound/hxread.py extraire FIXE DOSSIER [--filtre MOTIF] [--max N]   16-bit WAV (one per language)
tools/sound/hxread.py programme BALLMAP [ID]       programs: header, strings, links, bytes
tools/sound/hxread.py mesure [--tout]              measurements below
```

- Data: `$R3_SON`, otherwise the Mac installation of r3env. The WAV files go into the given folder or `$R3_SON_SORTIE`,
  **not into the repository**.
- The ADPCM decoder exists in Python (readable, slow) and in C, `tools/sound/ubiadpcm.c`. The C is compiled on the fly
  into `$TMPDIR` and loaded by ctypes; it will serve as the basis for the backend.

**Complete measurement** (`mesure --tout`, 26 s):

| Measurement | Result |
|---|---|
| Banks read without error, objects covering the file exactly | 63 / 63 |
| Objects split / understood field by field | 61,613 / 60,808 (98.7%); remainder: 804 programs, 1 actor |
| Index and language links resolved in their bank | 52,691 / 52,691 |
| Distinct sounds decoded | 7,513 / 7,513 (5,696 ADPCM, 476 min; 1,817 PCM, 30 min) |
| Decoded length = header and `ump3` | 5,696 / 5,696 |
| Frame headers bit-for-bit equal to the decoded state | 99.55% (differences: encoder, §3.2) |
| Saturation | 0.00005% of the samples |

Sounds extracted for later listening, outside the repository: `extraire FIXE <dossier>`, 400 WAV files (including all the languages
of the voices).

## 6. Plan of the SDL3 backend (`port/sound/sdl3/`, behind `r3_sound.h`)

### 6.1 What is needed

| Block | Content | Estimated size |
|---|---|---|
| Bank reader | index, 7 classes, global table `(genre, mot bas) → objet` with a count per group (`fixe`, `transitN`, `GAME`), case-insensitive names, missing banks ignored | 500 lines of C |
| Data | `Data.hos` read once (42 MB) or on demand with a cache; `Data.hst` opened as a stream, with one reader per voice | 150 |
| Decoders | PCM; Ubi ADPCM based on `ubiadpcm.c`, to be turned into a stream: decode subframe by subframe (1,536 codes), keep the state; repositioning through the frame header | 250 |
| Resources | sound (dB volume, loop, language), random (draw, silence), switch (`lSwitch`), pitch randomness of the event | 200 |
| Mixer | voice → resampling (11,025, 22,050 or 44,100 Hz to 44,100; linear, or one SDL_AudioStream per voice) → gain (dB of the object, the sound, the event, the bus) → panning → sum in floats → output `SDL_AudioStream`. SDL's audio thread pulls; `R3SND_Update` pushes the state under a lock | 400 |
| Buses | 5 lines in dB (`R3SND_SetBusVolume`), jingles already done by the glue | 30 |
| 3D | gain by distance (8 → 64 by default, or the object's attenuation), panning from the direction seen from the nearest microphone, `bAudible`, panning cut-off (`R3SND_SetPan`). Doppler unnecessary: empty in the Mac port | 150 |
| Markers | phonemes `A`–`F` of the dialogues, musical markers: returned by `R3SND_PollMarker` when the playback position passes them | 80 |
| Themes | **option A, recommended**: small VM (≈ 40 opcodes known from the listing, handler calls, stack, timers) that executes `themeprog.hxc` and the level programs as they are; **option B**: manager rewritten in C from the source (300 lines) and playback of the themes by pattern (parts = links, transition parameter); shorter, but fragile if a template differs | A: 700–900; B: 350 |
| Tests | rereading of the banks, decoding compared with the WAV files of `hxread.py` (CRC), "level" scenario on the bench | 200 |

**Estimate: 2,500 to 3,000 lines of C, that is about 2 to 3 weeks.** Recommended order:
1. banks and PCM;
2. streamed ADPCM;
3. mixer and buses;
4. resources;
5. 3D;
6. themes;
7. markers.

The "flat" sounds (menus, single-part music) are audible from step 3 onwards.

### 6.1 bis Status (2026-12-10): step 1 done

- `port/sound/common/` (standard C only): `r3snd_bank` (banks, groups, object table, reference-counted cache of the
  data, case-insensitive names through a resolver of the backend), `r3snd_dec` (PCM and Ubi ADPCM **streamed**, subframe by
  subframe; identical to `ubiadpcm.c` on the 5,696 sounds of `Data.hst`, read in chunks of 777 sample frames),
  `r3snd_res` (event → sound: language, draw, switch, randomness, gain).
- `port/sound/sdl3/`: `R3_SOUND=sdl3`. Floating-point mixer in the callback of an `SDL_AudioStream`; see the header of the
  file. `port/sound/sdl3/r3snd_common.c` includes the common part (build.sh compiles only the backend's folder).
- Themes: first part (first link of the program) played in a loop until the stop. The VM is step 2.
  **Outdated**: the VM has since been done (§4.3, "SDL3 backend (2026-12-10)"; outro part on 2026-12-11).
- Test: `tools/sound/sndtest.sh SORTIE` (offline, without a loudspeaker; Mac, PC, SDL device `dummy`).

### 6.2 What is missing from `r3_sound.h`

Added on 2026-12-10: `R3SND_SetLanguage`, `R3SND_StopVoiceMode` (soft / immediate), `R3SND_StopAll`, contract
"missing bank: 0 without error" and rule for the `drivers` folder. Musical markers done on 2026-12-11 (below).


- **Language of the voices**: `R3SND_SetLanguage(fr|en|de|es|it)` is needed, or the backend must read the game's setting,
  to choose the multilingual `CPCWavResData` entry.
- **64-bit identifiers**: `ulEventId` on 32 bits is enough (kind 1 implicit, unique low word). `ulResId` must
  remain "low word of kind 3". The data of the sounds (random 64-bit uuids) stay internal to the backend.
- **Theme**: nothing to add to launch a theme (it is an `R3SND_Play` on a program). But:
  - `bLoop` has no meaning for a theme, whose end comes only through a stop;
  - stopping a theme must go through `OnStop` (musical outro), not through a cut: `R3SND_StopVoice` must
    be able to be "soft";
  - `ReInit` corresponds to the general stop (`SND_fn_vKillAllObjectSound`). An `R3SND_StopAll` is needed, or a
    flag on `StopVoice`.
- **Musical markers** (done on 2026-12-11): `R3SND_Marker` carries the label (`szLabel`, 32 bytes). Any
  marker of a part of the audible theme is an `R3SND_MARKER_MUSIC` (the manager stores each marker in
  `sMarker`, whatever the label); a waiting theme returns none before it starts. There is no
  conversion to an integer: the game receives the string in the buffers of the slots (son_usnd.md, § "Markers").
- **Volume per event**: `SND_fn_vChangeVolumeSound` is empty in the Mac port. Nothing to add.
- **Sample rate** of the sounds: internal to the backend.
- **Paths**: `R3SND_LoadBank` receives `trans\<niveau>` and names without a file (`12`, `I34`). The contract must
  say "0 without error if missing". The `drivers` folder is also needed for `themeprog.hxc`, which is not under
  `World\Sound`: either an additional `R3SND_AddDataDirectory` from the glue, or a fixed rule of the backend.
- **Thread**: `R3SND_Update` is called by the game thread; the voice ends and the markers must be collected
  under a lock from SDL's audio thread. This is provided for by the contract ("a backend that mixes in its own thread
  protects itself").

## Mac and PC: same files (verified on 2026-12-10)

SHA-1 hashes of all the sound files of the two versions (Mac 1.0.2 `Data/`, PC `Gamedatabin/` and the folder
`Drivers` extracted from the PC installer): the 122 files `.hxc`, `.bnh`, `Data.hst` and `Data.hos` present on both
sides are **byte-for-byte identical**, as is `drivers/themeprog.hxc` (3,261 bytes). Only
`themeprog.hxb` (source and listing of the theme manager) exists only on Mac: the PC installer does not contain
it, although `Rayman3.exe` mentions its name; the PC game therefore works without it, and the backend must not depend on it.
The format is consequently the same; only the decoding code differs (order of the sample pairs in memory
on Mac, §7), with no effect for a decoder that reads the bytes of the file. Names: mixed case on PC
(`ballmap.bnh`, `Fact_22.bnh`, `Data.hos`), upper case on Mac: the port must open these files
case-insensitively.

## 7. Peculiarities of the original

To be carried over to `docs/en/bugs_originaux.md` if desired.
- `my_g721_dec`: the lower bound of a1 compares a2 with a2 − 960 and therefore never acts.
- `unpack_input_mac`: for a final subframe of 4k + 1 or 4k + 2 bytes, the final word is read beyond the
  bytes of the subframe, in a leftover of the buffer. This affects at most the last 2 to 4 codes of a sound.
  `hxread.py` and `ubiadpcm.c` put zeros there.
- `GetDataSample`: the 1st sample of each channel is replaced by the word +8 of the 1st header (0 in practice).
- `TAdpcm::Decoder` on Mac stores two int16 in a 32-bit word with `a | b << 16`. On a big-endian
  processor, this reverses the order of each pair of samples in memory, unless there is processing downstream, which has
  not been followed. The PC, for its part, is in the natural order.
- In 0.45% of the frame headers, the encoder left a state slightly different from the one the decoder
  computes. This has no effect in continuous reading, and a minimal one after a repositioning.

## 8. Uncertainties

- Exact role of several fields:
  - flag 4 of the sounds (8, 0x10 and 0x20 are established, §2);
  - f38 = 0.5 and f1c = 1.0 of the sounds;
  - f20 and f24 of the events;
  - first float of the randoms.
  Their values are observed on all the banks, but their effect has been read only in part.
- Is the randomness of the events a pitch, a volume, or both? The draw has been reviewed, not its destination
  (indirect call).
- The flow of the bytecode of themes with several parts has not been read, but it is executed as is by the VM
  (§4.3): it is no longer an obstacle.
- The L/R order of the stereo on Mac (see §7).
- The bank names passed by the AI procedures 781 and 782.

## 9. HD version (PS3)

The `.HX3` banks of Rayman 3 HD (same objects, big-endian, data in 48 kHz ATRAC3) and their possible use
for an "HD sounds" mode: `docs/en/son_hd.md`, reader `tools/sound/hx3read.py`.

**3D flags of `CPCWavResData`** (`f_vSet2DParams`, 0x26cd30; PC around 0x41C02x): 8 = 3D volume applied (without it,
the sound keeps its volume at any distance: `VD_` lines in 0x6 or 0x16, `RSb_Helico01` in 0x15); 0x10 =
3D panning; 0x20 = 3D pitch (Doppler) on Mac, applied unconditionally on PC. A theme part can last
less than one game frame (`005b0131`, 10 samples, Intro_20): the backend returns silence while waiting for the next part
instead of ending the theme.
