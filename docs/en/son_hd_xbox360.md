# Sound: the data of Rayman 3 HD (Xbox 360) compared with the Mac and the PS3 (study of 2026-12-11)

*[Version française](../son_hd_xbox360.md)*

**Goal.** Find out whether the sound of the Xbox 360 HD version (XBLA, 2012) brings anything to the "HD sounds mode" considered
in `docs/en/son_hd.md` (PS3 study), and if not, why. The Mac/PC formats are described in `docs/en/son_banques.md`.

**Summary.**
- The Xbox banks (`.hxx`) are the Mac/PC banks exported for the Xbox ("Export project for XBOX"): same
  big-endian container as the `.HX3` files of the PS3, same objects, same names, same events. Only the classes
  of the data change: `CXBoxWavResData`, `CXBox{Static,Stream}HWWaveFileIdObj`.
- The codec is **XMA2** (Microsoft): a big-endian `WAVEFORMATEX` whose format code is **5** (Hxaudio's
  numbering, not 0x166), followed by a complete `XMA2WAVEFORMATEX`. ffmpeg (`xma2`) decodes it once wrapped in a RIFF.
- These are **the same recordings**, with the **same mix** as the Mac and the PS3 (median correlation 0.995), with
  the **same polarity as the Mac** (the PS3 is inverted) and the same +2 dB as the PS3 on the mono sounds.
- But **at the Mac sample rates** (11,025 or 22,050 Hz, slightly altered, see §3): **no gain in bandwidth**.
  The useful band is even a little narrower than on Mac (≈ 10.3 kHz instead of 11; ≈ 5.2 instead of 5.5), and the
  XMA coding adds an error of −18 to −26 dB, of the same order as the ATRAC3 of the PS3.
- Only exception: 15 sounds at 44 kHz, the 6 already at 44 kHz on Mac and 9 raised to 44 kHz (5 `OI_Diamond*`, going up to
  **20 kHz**, `AWb_RiverMedium01`, `BA_AirSpray01`, `03` and `04`), some of which are other versions than on Mac
  (§4).
- The Xbox copy is **intact** (complete indexes, complete `SoundBin.log`, data covered to the byte), unlike
  the decrypted PS3 copy.
- **Recommendation:** the **PS3 remains the source of the "HD sounds" mode**. The Xbox brings nothing better than the Mac,
  except for a handful of sounds; it can serve as an intact reference for the metadata. See §6.

## 1. Files

Folder `GAMEDATAbin/WORLD/SOUND/` of the extracted XBLA version. The names are in mixed case on disk
(`Static.hsx`, `Stream.h00`) and in capitals in the banks (`STATIC.HSX`, `..\STREAM.H01` in `trans/`).

| File | Count | Size | Content | PS3 | Mac |
|---|---|---|---|---|---|
| `<niveau>.hxx` | 60 (+ 2 in `trans/`) | 3.5 KB to 478 KB | banks | `.HX3`, 60 + 2 | `.HXC`, 60 + 2 |
| `<niveau>.bnh` | 60 (+ 2) | | text manifest (`cuuid(…) * file NOM * subtitle …`) | same | same |
| `Static.hsx` | 1 | 9.3 MB | 1,817 sounds in memory | 13.8 MB | `Data.hos`, 41.7 MB |
| `Stream.h00` | 1 | 209.7 MB | 3,711 streamed sounds | 4,024 sounds, 209.7 MB | `Data.hst` (510 MB, a single file) |
| `Stream.h01` | 1 | 117.6 MB | 1,970 streamed sounds | 1,657 sounds, 101.5 MB | same |
| `SoundBin.log` | 1 | 2.6 KB | "Export project for XBOX", one line per bank, "End export project" | damaged at the end | — |
| `Rayman3.def` | 1 | 1.4 KB | list of the 98 `.hxe` "groups" of the Hxaudio project (`A_BackLoops.hxe`…): tool file, useless to the game | — | — |

- Same lists of banks as the PS3 and the Mac (the Mac also has `drivers/themeprog.hxc`, outside this folder).
- The data files are **raw XMA streams placed end to end**, aligned on 0x800: the 7,498 distinct sounds
  cover the three files exactly, with no hole and no overlap. All the headers live in the banks.
- Distribution: `Static.hsx` contains exactly the sounds of `Data.hos` (1,816 matched, plus a duplicate `Vide`), `Stream.h00`/`h01` those
  of `Data.hst`. The cut between H00 and H01 is not the same as on PS3 (313 sounds of the PS3 `STREAM.H00` are in the
  Xbox `Stream.h01`).
- **Integrity:** no truncated index entry (0 out of 62 banks, against 58 on PS3), `SoundBin.log` ends
  with "End export project", the ends of the data files fall on the end of the last sound.

## 2. `.hxx` banks

### 2.1 Container and common objects

Exactly the container of the `.HX3` files (`son_hd.md` §2.1): all big-endian, index `XDNI` version 2, languages in
natural order. The objects cover `[4, index[` with no hole. `hxxread.py` therefore reuses the PS3 reader (`hx3read.py`)
and replaces only the parsers of the Xbox classes.

| Class | Xbox | PS3 | Mac |
|---|---|---|---|
| `CEventResData` | 10,672 | 10,546 | 10,675 |
| `CXBoxWavResData` / `CPS3…` / `CPCWavResData` | 17,278 | 17,278 | 17,281 |
| `CRandomResData`, `CSwitchResData` | 1,729, 74 | same | same |
| `CProgramResData` | 803, **version 9** | 803, version 3 | 803 (+ `themeprog`), version 9 |
| `CXBoxStaticHWWaveFileIdObj` | 11,694 (1,817 distinct) | 11,694 | `CPCWaveFileIdObj` → `Data.hos` |
| `CXBoxStreamHWWaveFileIdObj` | 19,344 (5,681 distinct) | 19,344 | `CPCWaveFileIdObj` → `Data.hst` |

- **Events.** 10,671 out of 10,672 are identical to the Mac field for field (same uuid). The extra one is linked to
  `VO_KN50_Ref1_01_05`; the 4 Mac ones linked to the absent sounds (below) are missing. The PS3, for its part, lacks
  **126 events** that the Mac and the Xbox have: `Play_VDr_GENE_*`, 6 per bank in 21 banks.
- **Sounds (`CXBoxWavResData`).** Identical to the PS3 for 17,276 out of 17,278 (version 1 with name, attenuation =
  −Mac volume, same flags **including bit 0x10** of the 563 sounds, language table without a default sound). The other
  2 differ only by the volume.
- **Extra or missing sounds** (by name, bank by bank):
  - extra compared with the Mac: `VO_KN50_Ref1_01_05` (SEA_10), as on PS3;
  - missing compared with the Mac: `MJ_Rm_01TrickC` (SEA_10), `VD_SW51_Razo_00_03b`, `_03c`, `_04a` (SWAMP_51);
  - compared with the PS3: no difference in names.
- **Theme programs.** Version 9 like the Mac, big-endian integers, same strings, but longer by 151 to
  6,647 bytes (like those of the PS3) (the internal offsets change). Not studied, as on PS3.

### 2.2 `CXBox{Static,Stream}HWWaveFileIdObj`

After the class and the uuid (all big-endian):

```
u32  offset in the external file           u32  size (multiple of 0x800)
u32  version (1)
f32  attenuation in dB (= PS3; 0 written 0x80ffffff)
u8   flags: 1 external, 2 stream, 4 (meaning unknown, 25 sounds; 26 on PS3) → 1,817 × 1, 5,656 × 3, 25 × 7
WAVEFORMATEX (18 bytes)
       u16 format = 5     u16 channels   u32 sample rate (see §3)    u32 bytes/s      u16 alignment (2 × channels)
       u16 bits = 16      u16 cbSize = 34
XMA2WAVEFORMATEX, the rest (34 bytes)
       u16 NumStreams = 1         u32 ChannelMask = 0         u32 SamplesEncoded (multiple of 512)
       u32 BytesPerBlock = 0x800  u32 PlayBegin = 0           u32 PlayLength (= number of Mac samples)
       u32 LoopBegin = 384        u32 LoopLength (multiple of 128; = actual length of the sound)
       u8  LoopCount = 0xff       u8  EncoderVersion = 4      u16 BlockCount (= size / 0x800)
u32  markers present (0/1); if 1: u32 n, { u32 position, str label } × n
str  file: STATIC.HSX, STREAM.H00, STREAM.H01 or ..\STREAM.H01 (banks of trans/)
```

- The constant values are checked on the 7,498 distinct sounds.
- The format code 5 is not a Microsoft code (XMA2 = 0x166): it is Hxaudio's codec identifier (1 PCM and
  2 Ubi ADPCM on Mac/PC). The extension block is a standard `XMA2WAVEFORMATEX`.
- The loop fields are filled for **all** the sounds, looped or not: the actual loop is decided by the game
  (flags of the `CXBoxWavResData`), not by the header.
- **Markers:** identical to the PS3 for 3,048 sounds out of 3,054 (the other 6 are the dialogues that the PS3 replaced,
  §4). They are therefore, as on PS3, counted **in samples at the Mac sample rate** (example: `VD_IN15_Murf_03_01`
  en, marker `2` at 69,031 for 69,032 Mac samples and 68,992 Xbox samples). Identical to the Mac for 2,287 out of
  3,054; elsewhere, it is mostly the end marker `2` that is missing, as on PS3.

## 3. Codec: XMA2, at the Mac sample rates

- **Packets.** XMA2 stream in packets of 2,048 bytes, a single stream (mono or stereo), one packet per block.
  - The header of each of the 164,352 packets is consistent: non-zero frame count, metadata 1, no skip; it
    announces 1,277,077 frames in all.
  - No encryption.
- **Decoding.** ffmpeg 4.4 (`xma2` decoder) is enough. The stream is wrapped in a RIFF WAVE with format 0x0166, with the
  same `WAVEFORMATEX` (little-endian) and the 34 bytes of the extension copied field by field. vgmstream also reads
  these banks (format "Ubi HX"); neither installed nor tried here.
- **Delay.** In the ffmpeg output, the sound starts at sample **576** (512 + 64), at all sample rates.
  Measured by correlation with the Mac on 149 sounds out of 149 (excluding the 5 `OI_Diamond*`, which are from another source).
  `PlayBegin` is 0 and `LoopBegin` 384 everywhere: neither of the two gives this offset.
- **Length and sample rate.** Hxaudio **resampled each sound** so that its length is a multiple of 128
  samples (constraint of XMA loops), and it corrected the sample rate to keep the duration and the pitch:
  - `LoopLength` = number of Mac samples rounded to the nearest multiple of 128;
  - `PlayLength` = number of Mac samples (7,479 sounds out of 7,497 matched; the others are the sounds of another
    version, §4);
  - sample rate = Mac sample rate × `LoopLength` / `PlayLength`, rounded to the hertz (7,484 out of 7,497).

  This is what gives the "odd" sample rates: 10,951 to 11,226 Hz and 22,019 to 22,283 Hz for the ordinary
  sounds; down to 9,621 Hz for the sounds of 440 samples (`Vide`, brought to 384); 282,240 Hz for
  `MI_Con_02ExploInB05`, which has 10 samples on Mac and 128 here.
  - The useful sound is `LoopLength` samples long at the sample rate of the header. `PlayLength` is a number of Mac
    samples: cutting at `PlayLength` adds up to 64 samples of padding.
  - Checked on 30 looped sounds: the jump at the loop point (end → start), with the cut [576, 576 + `LoopLength`[,
    reproduces that of the Mac sound, sound by sound (median 0.67 against 0.61, relative to the average slope of the signal). With
    an offset of ±64 or a cut at `PlayLength`, the agreement disappears.
- **Formats (distinct sounds).**
  - Mono: 1,817 sounds at ≈ 11 kHz, 3,739 at ≈ 22 kHz and 15 at 44 kHz. Among the sounds at ≈ 11 kHz, 79 are below 10 kHz:
    they are very short sounds, for which the rounding to 128 samples weighs heavily.
  - Stereo: 8 in `Static.hsx` (11 or 22 kHz) and 1,919 at 22 kHz in the streams.
- **Bit rates (variable-quality XMA).** Median per sound; bit rate of the file in parentheses:

  | Format | Xbox | PS3 (ATRAC3) |
  |---|---|---|
  | mono ≈ 11 kHz | 34 to 39 kbit/s (`Static.hsx`: 40.7 on average) | 57 kbit/s (at 48 kHz) |
  | mono ≈ 22 kHz (voices, long effects) | 55 to 59 kbit/s | 57 kbit/s |
  | stereo 22 kHz (music) | 123 kbit/s (H00: 89, H01: 97.7 on average) | 114 kbit/s |
  | mono 44 kHz | 82 to 91 kbit/s | 57 kbit/s |

- **Total duration:** 30.4 + 314.3 + 160.5 min = 8.4 h, as on Mac and PS3. Data: 336.6 MB.

## 4. Measured comparison with the Mac and the PS3

Tools:
- `tools/sound/hxxread.py mesure --mac --ps3`, on all the banks;
- analysis scripts (numpy) kept outside the repository, on a sample of 154 sounds: up to 40 per Mac format
  class, plus the sounds studied in detail in `son_hd.md`.

The "common band" here is that of the Xbox (90% of its Nyquist frequency); the Mac is resampled on the
Xbox grid (`LoopLength` samples); the PS3 is cut at the Mac length, put back in Mac polarity, then
resampled in the same way.

**Content.**
- Duration equal to that of the Mac (to within the sample rate rounding, ≤ 23 ppm) for **7,485 of the 7,497** matched data items.
  The other 12 are:
  - 9 **re-edited dialogues, the same as on PS3**: `VD_ME20_Glob_00_02` (5 languages), `VD_IN20_Fees_04_04` (de, en,
    es) and `VD_IN20_Fees_02_09b` (en);
  - `BA_AirSpray01`/`04`, longer, as on PS3;
  - `OI_DiamondA03`: the header carries the length of `OI_DiamondA02` (88,812 samples, that is +10 ms), whereas
    the data is indeed that of `A03` (correlation 0.91 with the Mac). This is an error of the Xbox export.
- Against the PS3: same durations everywhere except **6 dialogues that the PS3 replaced and that the Xbox kept as on
  Mac**: `VD_GENE_Glob_00_01*` (fr, 5 sounds) and `VD_SW50_Razo_01_01` (de).
- For the sounds of the same duration: median correlation **0.995** (from 0.972 to 1.000), with 149 sounds out of 149. The
  mix is the same.
- **Polarity: the same as the Mac** (149 out of 149). It is the PS3 that is inverted.
- **Level (Xbox − Mac), measured by least squares in the common band:**
  - mono: **+2.0 dB** (97 sounds out of 101; the other 4 at 0 dB);
  - stereo 22 kHz: +0.1 dB;
  - stereo 11 kHz (4 sounds, PCM): +2.0 dB.

  This is the same difference as on PS3: the two HD versions are exported from the same sources.
- **Sources.** The three errors (XMA, ATRAC3, and the difference of the Mac from the common source) are separated from the three
  pairwise differences. On the sounds whose Mac version is in ADPCM, the estimated difference of the Mac from the source is −25 to −30 dB, and
  not zero. The Xbox was therefore encoded **from the sources**, brought to the Mac sample rates, and not from the
  decoded Mac data. For the Mac sounds in 11 kHz PCM, the estimated difference of the Mac is null, as expected: the Mac is
  exact there.

**Bandwidth**: highest frequency at −60 dB from the peak of the average spectrum. Medians over the sample:

| Mac format of the sound | Mac | Xbox | PS3 |
|---|---|---|---|
| PCM 11,025 Hz mono (sound effects of `Data.hos`, 40 sounds) | 5.5 kHz | **5.1 kHz** | 9.8 kHz |
| PCM 22,050 Hz mono (sound effects) | 11 kHz | 10.0 kHz | 14 to 15 kHz |
| ADPCM 22,050 Hz stereo (music, 40 sounds) | 11 kHz | **10.3 kHz** | 15 kHz |
| ADPCM 22,050 Hz mono (long effects) | 11 kHz | 8.3 kHz (6 to 11) | 11.5 kHz |
| Voices (39 sounds, all languages) | 11 kHz | **10.4 kHz** | 15 kHz |
| PCM 44,100 Hz (`PC_Throw01`) | 8.2 kHz | 8.2 kHz | 7.9 kHz |
| `OI_Diamond*` (Mac PCM 22 kHz; Xbox 44 kHz) | 11 kHz | **19.6 to 20.4 kHz** | 15 kHz |

- The XMA encoder cuts at about 93 to 95% of the Nyquist frequency: the Xbox loses the top of the Mac band
  (10.3 kHz against 11; 5.1 against 5.5).
- Sounds at 44 kHz on Xbox: the 6 sounds at 44 kHz of the Mac, plus `AWb_RiverMedium01` (Mac 11 kHz), `BA_AirSpray01`, `03`
  and `04` (Mac 11 kHz) and the 5 `OI_Diamond*` (Mac 22 kHz).
  - The `OI_Diamond*` are **different versions** from those of the Mac: correlation from 0.85 to 0.97, and an
    offset of 65 samples at the head. Those of the PS3 are different again.
  - These are the only sounds where the Xbox exceeds the PS3 in bandwidth.

**Difference in the common band.** The best copy of the reference sound is subtracted from the Xbox sound (gain; no
sign change needed). The table takes up the sounds of `son_hd.md` §4:

| Sound | Mac | Xbox | Xbox − Mac | < 4 kHz | < 2 kHz | Xbox − PS3 | PS3 − Mac |
|---|---|---|---|---|---|---|---|
| `MB_BallMap` (music, 173 s) | ADPCM 22 kHz st. | 113 kbit/s | −18.6 dB | −20.4 | −22.2 | −15.0 | −15.7 |
| `MV_Rm_01SnipeA` (music) | ADPCM 22 kHz st. | 104 kbit/s | −18.4 | −19.9 | −22.0 | −15.5 | −16.5 |
| `VD_IN20_Murf_03_01` fr / en | ADPCM 22 kHz | 54 / 62 kbit/s | −18.6 / −21.3 | −19.9 / −21.9 | −21.8 / −23.7 | −15.9 / −18.1 | −17.3 / −20.3 |
| `OI_PickUp01` (sound effect) | PCM 22 kHz | 41 kbit/s | −26.2 | −26.1 | −24.1 | −13.5 | −13.7 |
| `ARb_WindBig01` (wind) | PCM 11 kHz | 32 kbit/s | −18.1 | −18.4 | −19.1 | −16.5 | −21.0 |
| `PL_DarkLaugh02` | PCM 11 kHz | 45 kbit/s | −22.0 | −22.2 | −22.8 | −20.3 | −25.1 |
| `PC_Throw01` | PCM 44 kHz | 97 kbit/s | −29.5 | −30.1 | −32.9 | −23.3 | −24.7 |

Medians per class (sample): Xbox − Mac = −18.5 dB (PCM 11 kHz mono), −21.9 dB (music), −19.3 dB (voices),
−20.6 dB (ADPCM 22 kHz mono).

Reading:
- when the Mac is in PCM, the difference is **the XMA coding error**: −18 to −30 dB depending on the sound. In the same band,
  it is of the same order as the ATRAC3 of the PS3, often a little better (XMA spends its bits on a narrower
  band);
- the XMA error is perceptual, like that of ATRAC3; no listening test was done (no speakers).

**Quality assessment.**
- Within the Mac band, the Xbox is neither better nor more faithful than the Mac: same source, same sample rate, less
  of the top of the band, plus a lossy coding error. The Mac data (exact PCM for 1,817 sound effects, 4-bit
  ADPCM elsewhere) remains the best "low definition" version.
- The PS3 keeps the decisive advantage of the bandwidth (15 kHz) for the music, the voices and the sound effects.

## 5. Reader: `tools/sound/hxxread.py`

```
hxxread.py liste BANQUE [--tout]
hxxread.py extraire BANQUE DOSSIER [--filtre MOTIF] [--max N] [--langue fr,en] [--brut]
hxxread.py mesure [--paquets] [--mac] [--ps3]
```

- Data: `$R3_SON_XBOX`, otherwise the extracted copy of the XBLA. Reuses `hx3read.py` (container, common objects, and
  PS3 banks for `--ps3`) and `hxread.py` (Mac banks for `--mac`).
- Decoding: `ffmpeg` in the PATH.
- `extraire` writes 16-bit PCM at the sample rate of the header, without the 576 samples at the head and cut at
  `LoopLength`. The polarity is already that of the Mac. `--brut` writes the XMA as is in a RIFF WAVE 0x0166.
- `mesure`: classes, formats, constant fields, coverage of the files. `--paquets` checks the header of each
  XMA packet; `--mac` / `--ps3` match by bank, name and language, then compare durations and markers. The whole
  takes about 4 s.

## 6. Recommendation for the port

**The best source for an "HD sounds" mode remains the PS3** (`son_hd.md` §6):

| Criterion | Mac (reference) | PS3 | Xbox 360 |
|---|---|---|---|
| Sample rate | 11 / 22 kHz (6 sounds at 44) | **48 kHz everywhere** | 11 / 22 kHz altered (15 sounds at 44) |
| Useful band | 5.5 / 11 kHz | **≈ 15 kHz** (≈ 10 kHz for the sound effects at 11 kHz on Mac) | 5.1 / 10.3 kHz |
| Coding | exact PCM (sound effects) or 4-bit ADPCM | ATRAC3, 57 / 114 kbit/s | XMA2, ≈ 39 / 59 / 123 kbit/s |
| Error in the Mac band | 0 (PCM) | −14 to −25 dB | −18 to −30 dB |
| Polarity, level | reference | inverted; mono +2 dB | **as Mac**; mono +2 dB |
| Sounds different from the Mac | — | 17 | 12 (9 of them in common with the PS3) |
| Working copy | intact | ends of files damaged | **intact** |

- **Xbox as an HD source: no.** It brings no band beyond the Mac and adds a coding error. The
  resampling to the nearest 128 samples also alters each sound, very slightly.
- **Useful uses of the Xbox:**
  1. **Intact reference of the HD metadata**: sounds, markers and flags identical to the PS3. It makes it possible to
     check or complete what the decrypted PS3 copy lost at the end of the files (last index entry).
  2. **A few sounds at 44 kHz**, as an option only: the `OI_Diamond*` go up to 20 kHz, above the PS3. But
     they are other versions than on Mac (attack shifted by 1.5 ms, different timbre), and the header
     of `OI_DiamondA03` has a wrong length. Marginal gain: they are left on the Mac or the PS3 version by default.
  3. **Fallback** if the user only has the Xbox version: technically possible, but with no audible benefit over the
     Mac. Better not to offer it as "HD".
- **Corrections at import, if the Xbox is read all the same** (for example for the sounds above):
  - remove the first **576** samples of the decoder output, then keep **`LoopLength`** samples:
    this is the whole sound, loopable as is;
  - play at the **sample rate of the header**, which is not standard: the mixer already resamples (`son_banques.md`
    §6.1), otherwise convert to 48 kHz at import. Never force 11,025 or 22,050 Hz: the pitch would be
    off, by up to 1.8% for ordinary sounds and far more for the very short ones (§3);
  - **do not invert the polarity** (unlike the PS3);
  - per-sound **gain**, computed at import against the Mac: in general −2 dB on mono, 0 on 22 kHz stereo;
  - **markers**: keep the Mac ones and convert them by position × `LoopLength` / `PlayLength`; those of the Xbox
    are in Mac samples;
  - `OI_DiamondA03`: take the length of the Mac (44,174 samples at 22,050 Hz, that is 88,366 at 44,109 Hz), not
    `PlayLength`;
  - no lossy re-encoding, for the same reasons as on PS3.
- **Rights:** as for the PS3, nothing is distributable; it would only be an import from the user's
  copy.

## 7. Uncertainties

- **Origin of the 576-sample delay.** Measured with ffmpeg 4.4. This offset comes from the stream (the encoder adds
  512 samples, plus 64 from decoding?); another decoder (vgmstream, hardware) might already remove part
  of it. It must be measured again if the decoder is changed.
- **`LoopBegin` = 384.** Its exact meaning is not established. It does not coincide with the start of the sound in the
  ffmpeg output; the actual loop is read as indicated in §3.
- **Flag 4 (25 sounds)** of the data: meaning unknown, as on PS3 (26 sounds).
- **Bandwidth of the mono ambiences in 22 kHz ADPCM** (8.3 kHz median): only 10 sounds in this class; the
  XMA encoder seems to cut lower there.
- **No listening test done**: the artifacts of XMA at 30–40 kbit/s (mono sound effects at 11 kHz) remain to be judged by ear.
- The separation of the three errors (§4) rests on medians of small samples: it is an order of magnitude, not
  a per-sound measurement.

**Study files (outside the repository, session scratchpad):**
- `audio_xbox/cmp/*_{Xbox,Mac,PS3}.wav`: sounds aligned and in Mac polarity;
- `.png` spectrograms of `MB_BallMap` and `VD_IN20_Murf_03_01` (fr);
- `sample2.jsonl`: measurements of the sample.
