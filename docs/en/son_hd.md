# Sound: the data of Rayman 3 HD (PS3) compared with Mac/PC (study of 2026-12-11)

*[Version française](../son_hd.md)*

**Goal.** Find out whether the sound of the HD version (PS3, 2012) can be used for a "remaster mode" of the port, and how.
The Mac/PC formats are described in `docs/en/son_banques.md`; the layer seen by the game, in `docs/en/son_usnd.md`.

**Summary.**
- The HD banks (`.HX3`) are the Mac/PC banks exported for the PS3: same container, same objects, same names,
  same events, but **big-endian**, with PS3 classes for the data.
- "AC3" in the class names means **ATRAC3** (Sony), not Dolby AC-3. Each sound carries an **MSF** header
  ("MSFC"): codec 5 = ATRAC3 at 152 bytes per channel and per frame of 1,024 samples, **48,000 Hz**, that is
  **57 kbit/s in mono, 114 kbit/s in stereo**. ffmpeg decodes it as is once wrapped in a RIFF.
- These are **the same recordings** as on Mac: same duration to within one frame for 7,480 sounds out of 7,497,
  correlation 0.99 in the common band. The HD signal has **inverted polarity** (151 sounds out of 151 measured).
- They come from **higher-definition sources**: the useful band goes up to **≈ 15 kHz** (cutoff of the
  ATRAC3 encoder), against 5.5 kHz (Mac sounds at 11,025 Hz) or 11 kHz (22,050 Hz) on Mac. The gain is clear for the music,
  the voices and most of the sound effects.
- The downside: perceptual coding at a modest bit rate. In the common band, the HD − Mac difference is at −19 to −23 dB
  from the signal, mostly ATRAC3 coding noise (masked to the ear in principle, but real). Nothing above 15 kHz.
- **Recommendation:** usable, as an **option** ("HD sounds") and **by substituting the data only**:
  keep the Mac banks, events and themes, and replace the playback of a sound with its HD version (lookup
  table by sound name and language). See §6.

**Xbox 360.** The XBLA version (XMA2, same sources at the Mac sample rates) brings no extra quality:
see `docs/en/son_hd_xbox360.md`. It reveals that the PS3 lacks 126 `Play_VDr_GENE_*` events of the Mac.

## 1. Files

Folder `USRDIR/GamedataBIN/WORLD/SOUND/` of the PS3 version (decrypted copy of the trial, NPUB30714).

| File | Count | Size | Content |
|---|---|---|---|
| `<NIVEAU>.HX3` | 60 (+ 2 in `trans/`) | 10 KB to 490 KB | banks; equivalent of the `.HXC` files |
| `<NIVEAU>.BNH` | 60 (+ 2) | | text manifest, as on Mac |
| `STATIC.HSX` | 1 | 13.8 MB | 1,817 sounds loaded in memory (equivalent of `Data.hos`) |
| `STREAM.H00` | 1 | 209.7 MB | 4,024 streamed sounds |
| `STREAM.H01` | 1 | 101.5 MB | 1,657 streamed sounds (`Data.hst` cut in two) |
| `SoundBin.log` | 1 | | export log: "Export project for PS3", one line per bank |

- The data files are **raw ATRAC3 streams placed end to end**, without headers: the 7,498 distinct sounds
  cover the three files exactly, with no hole and no overlap. All the headers live in the banks.
- The trial contains **all** the banks and all the sounds of the full game (same lists as on Mac).
- The decrypted copy has **its last bytes damaged** in each file: for example the end of the index of the
  `.HX3` files, or the end of `SoundBin.log`. It is no doubt a leftover of the decryption. In 58 banks out of 62, the
  last index entry is truncated. The reader repairs it: the last object stops at the index, and it has neither links
  nor languages. The data files end exactly at the end of the last sound, with no loss observed.

## 2. `.HX3` banks

### 2.1 Container

Same layout as the `.hxc` (`son_banques.md` §2.1), but **all integers and floats are big-endian**.

- `+0`: u32, offset of the index; then the objects one after the other.
- At the index, the signature reads `XDNI`: it is "INDX" written as a big-endian integer. Then come
  version 2, the number of entries, and the entries. An entry contains the class, the uuid, the offset, the size,
  a reserved field, the links and the languages, as on Mac.
- The language identifiers (`de  `, `en  `…) are written in natural order (on Mac, they are reversed).
- The uuids of the events and resources are **the same as on Mac**. The uuids of the sound data are
  different: they are random on both sides. Matching is therefore done by **sound name** and by language.

| Class | HD | Mac (same banks) |
|---|---|---|
| `CEventResData` | 10,546 | identical field for field, except 1 |
| `CPS3WavResData` / `CPCWavResData` | 17,278 | same names for 17,277 (17,281 on Mac); 1 extra HD sound: `VO_KN50_Ref1_01_05`, SEA_10; 4 Mac sounds missing: `MJ_Rm_01TrickC`, SEA_10, and three `VD_SW51_Razo_00_*`, SWAMP_51 |
| `CRandomResData`, `CSwitchResData` | 1,729, 74 | same counts |
| `CProgramResData` | 803 | version 3 instead of 9, longer by 150 to 6,600 bytes, same strings (not studied) |
| `CPS3StaticAC3WaveFileIdObj` | 11,694 (1,817 distinct) | ≈ `CPCWaveFileIdObj` to `Data.hos` |
| `CPS3StreamAC3WaveFileIdObj` | 19,344 (5,681 distinct) | ≈ `CPCWaveFileIdObj` to `Data.hst` |

### 2.2 Field differences

**`CPS3WavResData`.**
- Version **1**, but the name is present all the same (on Mac, version 3).
- The **volume is stored as a positive value**: it is an attenuation, equal to −(Mac volume). Checked on 17,250 sounds
  out of 17,250. The value 0 is written `0x80ffffff`, a denormalized "−0".
- Flags: the same, except that 563 sounds also have bit 0x10.
- Multilingual (flag 2): the table `{langue, uuid} × n` **replaces** the default uuid. There is no default sound
  in addition to the table, unlike on Mac.

**`CPS3{Static,Stream}AC3WaveFileIdObj`.** After the class and the uuid:

```
u32  offset in the external file           u32  size (= size in the MSF header)
u32  version (1)
f32  attenuation in dB (0, 3.03 or 4.07 = −Mac volume)
u8   flags: 1 external, 2 stream (Stream), 4 (meaning unknown, 26 sounds)
MSF  0x40 bytes, big-endian:
       "MSF" + 'C' (version)   u32 codec (5 everywhere)   u32 channels   u32 data size
       u32 sample rate (48,000)  u32 flags (0; 0x40 in stereo; 1 = loop marker 0, 15 sounds)
       s32 loop start and length (−1 otherwise), then 0xff padding
u32  markers present (0/1); if 1: u32 n, { u32 position, str label } × n
str  file: STATIC.HSX, STREAM.H00, STREAM.H01 or ..\STREAM.H01 (banks of trans/)
```

- **Markers.** These are the phonemes `A`–`F` of the dialogues, the musical markers `1`/`2`, and a few regions.
  Their positions are counted **in samples at the Mac sample rate** (11,025 or 22,050 Hz), not at 48 kHz: they were
  copied from the original sources. They are identical to the Mac for 2,283 sounds out of 3,054. In almost all
  the other cases, only the marker `2` placed at the very end of the sound is missing. In the 17 sounds of different length
  (§4), the positions that go past the new end are brought back to that end.

## 3. Codec: ATRAC3 in an MSF envelope

- **Identification.** MSF codec 5 = Sony's ATRAC3 "105 kbit/s", with frames of 152 bytes per channel.
  - In stereo, the channels are not coupled: a 304-byte frame contains the two channels one after the other.
  - Each 152-byte unit starts with the 6 bits `0x28` of the ATRAC3 unit header. This is the case for the
    2,138,649 units of the three files, without exception. That is why no AC-3 sync word (0x0B77)
    was found in them.
  - There is neither encryption nor scrambling.
- **Decoding.** ffmpeg (`atrac3` decoder) is enough. The stream is wrapped in a RIFF WAVE with format 0x0270, with a
  14-byte extension block: 1, 0x1000, coupling mode 0, 0, 1, 0. The block alignment is 152 × channels.
  vgmstream also reads the ATRAC3 of MSF files, but it was neither installed nor tried here.
- **Encoder delay.** **1,162 samples** (1,024 + 2 × 69) must be removed at the head of the decoded stream. This was
  checked by correlation with the Mac: on the 9 sounds compared, the offset is exactly 1,162.
- **Padding.** After the sound, the stream is filled up to the frame. We measure 886 to 2,012 samples more than
  the Mac duration, that is 18 to 42 ms of silence. **For a loop, it must be cut at the Mac length** (converted to
  48 kHz), otherwise a hole is heard at each turn.
- **Actual bit rates.** STATIC.HSX is at 59 kbit/s (almost all in mono); STREAM.H00 and H01 are at 85 and 92 kbit/s.
  - Formats: mono 1,809 + 3,762, stereo 8 + 1,919, all at 48 kHz.
  - Durations: 31 + 330 + 147 min, that is 8.5 h, as on Mac.

## 4. Measured comparison with the Mac

Tools:
- `tools/sound/hx3read.py mesure --mac --trames`, on all the banks;
- analysis scripts (numpy) kept outside the repository, on 9 chosen sounds, then on samples of 25 to 30 sounds per
  format class.

The WAV files and the figures are outside the repository (see the end of the document).

**Content.**
- Duration equal to within one frame for **7,480 of the 7,497** matched data items (by name and language).
- The other 17 are re-edited or re-recorded dialogues, shorter by 0.6 to 4 s (for example
  `VD_GENE_Glob_00_01*` in fr, `VD_SW50_Razo_01_01` in de, `VD_IN20_Fees_04_04` in 3 languages), plus two
  longer sound effects (`BA_AirSpray01`/`04`). `VD_IN20_Fees_04_04` in English has no correlation with the
  Mac version: it is another take.
- For the sounds of the same duration, the correlation in the common band is **0.99** (from 0.956 to 0.998). The mix
  is the same; no audible remastering in the measurements (levels, noise floor, peaks all similar).
- **Inverted polarity** everywhere: 151 sounds out of 151 in the samples, and the 9 sounds studied in detail.
- **Level:**
  - mono from Mac PCM: +1.9 dB;
  - mono voices: +2.0 dB;
  - mono from ADPCM: 0 or +2 dB depending on the sound;
  - stereo: 0 dB.
  There are a few clipped samples after decoding: 22 over 8 s for one piece of music.

**Bandwidth**: highest frequency at −60 dB from the peak of the average spectrum. Median over samples of 30 sounds:

| Mac format of the sound | Mac | HD | HD energy beyond the Mac limit |
|---|---|---|---|
| PCM 11,025 Hz mono (sound effects of `Data.hos`) | 5.5 kHz | **9.6 kHz** (1.4 to 15) | −33 dB |
| PCM 22,050 Hz mono | 11 kHz | **15 kHz** | −24 dB |
| ADPCM 22,050 Hz stereo (music) | 11 kHz | **15 kHz** | −33 dB |
| ADPCM 22,050 Hz mono (ambiences, long effects) | 11 kHz | 11.5 kHz (6 to 15) | −53 dB (little gain) |
| Voices (fr) | 11 kHz | **15 kHz** | −32 dB |
| PCM 44,100 Hz (6 sounds) | 8 kHz | 8 kHz | no gain |

- Above 16 kHz, the HD energy stays between −80 and −90 dB: this is the cutoff of the ATRAC3 encoder at this bit rate.
- The sources of the sound effects at 11 kHz on Mac were most often at 22 kHz (HD band ≈ 10 kHz). The sources of the
  music and voices were at least at 32 kHz.

**Difference in the common band.** The HD sound is brought to the Mac sample rate, then the best copy of the Mac
sound (gain and sign) is subtracted.

| Sound | Mac | HD | Total difference | < 4 kHz | < 2 kHz |
|---|---|---|---|---|---|
| `MB_BallMap` (music, 173 s) | ADPCM 22 kHz st. | 114 kbit/s | −15.8 dB | −17.6 | −19.6 |
| `MV_Rm_01SnipeA` (music) | ADPCM 22 kHz st. | 114 kbit/s | −16.1 | −17.6 | −19.6 |
| `VD_IN20_Murf_03_01` fr / en (voice) | ADPCM 22 kHz | 57 kbit/s | −16.8 / −19.4 | −19.1 / −20.2 | −21.1 / −21.7 |
| `OI_PickUp01` (sound effect) | PCM 22 kHz | 57 kbit/s | −13.5 | −24.0 | −23.6 |
| `ARb_WindBig01` (wind) | PCM 11 kHz | 57 kbit/s | −19.9 | −22.8 | −25.3 |
| `PL_DarkLaugh02` | PCM 11 kHz | 57 kbit/s | −23.8 | −25.1 | −26.6 |
| `PC_Throw01` | PCM 44 kHz | 57 kbit/s | −24.7 | −25.0 | −26.1 |

Reading:
- when the Mac sound is in PCM, that is, exact, the difference (−20 to −26 dB) is **the ATRAC3 coding error**;
- with the Mac ADPCM, the difference is a little larger (−16 to −20 dB): it is the sum of the two errors;
- the ATRAC3 error is shaped to sit under the masking. It does not show in the noise floor of the silences,
  which is equal to within ±2 dB (measured in 20 ms frames). But at 57 kbit/s in mono, it may be heard on
  sharp transients or pure tones (pre-echo, "warbling"); no listening test was done (no
  speakers).

**Quality assessment.**
- Very clear gain in clarity for the music, the voices, and the sound effects that were at 11 kHz.
- No benefit for the 6 sounds at 44 kHz, nor for part of the mono ambiences.
- The coding noise is of another kind than that of the Mac ADPCM: it is perceptual instead of being a wideband
  hiss, and at roughly the same level.

## 5. Reader: `tools/sound/hx3read.py`

```
hx3read.py liste BANQUE [--tout]
hx3read.py extraire BANQUE DOSSIER [--filtre MOTIF] [--max N] [--langue fr,en] [--brut] [--comme-mac]
hx3read.py mesure [--trames] [--mac]
```

- Data: `$R3_SON_HD`, otherwise the decrypted copy of the trial.
- Decoding: `ffmpeg` in the PATH.
- `extraire` writes 16-bit PCM at 48 kHz without the encoder delay. `--comme-mac` puts the polarity back in the Mac
  direction; `--brut` writes the ATRAC3 as is in a RIFF WAVE 0x0270.
- `mesure --mac` matches with the Mac banks through `hxread.py` (durations, markers); `--trames` checks the header of
  each ATRAC3 unit. The two together take about 3 s.

## 6. Recommendation for the port

**Usable: yes, as an option, without touching the sound logic.**

1. **What is kept from the Mac.** The banks, events, randoms, switches, theme programs, volumes and
   flags. They are identical or equivalent, and the backend (`port/sound/common/`) already reads them. The HD
   programs (version 3) were not studied: there is no need to read them.
2. **What is replaced.** Only the **sample** of a `CPCWaveFileIdObj`.
   - Lookup table: `(banque, nom du son, langue)` gives the HD location. Better still,
     `(fichier Mac, décalage datx)` gives the HD location (file, offset, size, channels).
   - It is built once, when the HD data is imported, with the same matching logic as
     `hx3read.py mesure --mac`.
   - The 17 sounds of different length stay on the **Mac** version by default. They are in sync neither with their markers
     nor with the original subtitles. They can be offered separately.
3. **Decoding.** Two ways:
   - **(a) conversion at import (recommended).** A tool outside the game decodes the ATRAC3 (ffmpeg or libavcodec) to
     a local cache of the user, in PCM or in 48 kHz FLAC. It applies the corrections of point 4 at the same time.
     The backend then only gains a 48 kHz PCM reader, or a FLAC one (dr_flac, a single header). As for space: 8.5 h of
     sound at 48 kHz take ≈ 2 to 2.5 GB in FLAC, ≈ 4 GB in PCM.
   - **(b) decoding on the fly.** The HD files are read as they are (325 MB) with an ATRAC3 decoder in the backend:
     libavcodec, under the LGPL, or a port of the decoder (≈ 1,500 lines). It is lighter on disk, but it
     adds a heavy dependency and one decoder per streamed voice. The frames are 1,024 samples long, which allows
     seeking to within one frame.
   - No lossy re-encoding (Opus, Vorbis): it would stack two codings.
4. **Corrections to apply.** They are applied at conversion; in way (b), at playback.
   - Remove the **1,162** samples at the head.
   - **Cut at the Mac length**: number of Mac samples × 48,000 / Mac sample rate. This is essential for the
     loops (flag 1) and for the end of a voice to come at the same time.
   - **Invert the polarity.** It has no audible effect on its own, but it avoids cancellations if a Mac sound and an HD
     sound overlap, for example during a theme transition or if a language is missing.
   - **Gain.** Bring each sound to the Mac level with its own gain, computed at import by least squares over the
     common band (in general −2 dB on mono, 0 on stereo). Otherwise the mono voices and sound effects end up
     2 dB above the original mix.
   - Keep the saturation at ±32,767 after the gain.
5. **Markers** (phonemes, musical markers). The **Mac** ones are kept, in samples at the Mac sample rate, and the
   position is multiplied by 48,000 / Mac sample rate when comparing with the HD playback position.
6. **Mixer.** It already resamples to the output (see `son_banques.md` §6.1). A 48 kHz output avoids
   any resampling of the HD sounds. Nothing else changes in `r3_sound.h`.
7. **Rights and use.** The HD data is not distributable. The mode is only an import from the user's PS3
   copy. The trial is technically enough: it contains all the sounds.

**The remaster mode is worth the cost:**
- **yes** for the music and voices: the band goes from 11 to 15 kHz, with a lower coding noise than the 4-bit
  ADPCM on dense pieces;
- **yes** for the ≈ 1,800 sound effects stored at 11 kHz on Mac, whose band doubles;
- **neutral** for the 6 sounds at 44 kHz and part of the mono ambiences, which can be left on the Mac version.

If "lossless" quality is wanted later, sources other than the PS3 would be needed: the 15 kHz limit and
the ATRAC3 noise are permanent in this data. An "upscale" (band extension) would start better from the HD than from the
Mac.

## 7. Uncertainties

- Flag 4 of the HD data (26 sounds) and bit 0x10 added to 563 sounds: meaning not established.
- The HD theme programs (version 3) are not read.
- No listening test done: the perceptual artifacts of ATRAC3 at 57 kbit/s remain to be judged by ear.
- The +2 dB gain was only measured on a sample (151 sounds); the per-sound gain, computed at import, makes the
  question moot.

**Study files (outside the repository, session scratchpad):**
- comparison WAV files `_HD48k`/`_Mac*`, aligned and put back in Mac polarity;
- `spectres_mac_hd.png` (average spectra);
- `.png` spectrograms;
- `mesures.json`.
