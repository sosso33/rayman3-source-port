# Lesson 7 — Sound: an event, a bank, `sndtest`

*[Version française](../07-son.md)*

## Goal

Follow a sound request of the game to its name in the bank, know where each level lives (game, glue, interface, backend),
and test the SDL3 backend without the game and without a speaker using `sndtest`, by breaking the ADPCM decoder.

## Read

* `docs/en/son_usnd.md`, "Architecture" (the four-level diagram) and "The usnd model as the game sees it". The
  project's decision: Ubisoft's sound library, usnd, **is not decompiled**; only its interface is rewritten.
* `docs/en/son_banques.md`, "1. Inventory" up to the table "What is loaded, and when", and "4.1 Resolution chain".
* `port/sound/r3_sound.h`: the `R3SND_…` functions (one page).
* `port/glue/snd.c`: `SND_fn_s32SendRequestSound` (`0x1e3000`) and `r3snd_bTrace`.
* `tools/sound/sndtest.c`: the header comment only (what it checks).

## The four levels

| level | where | role |
|---|---|---|
| game | `src/snd/snd.c` | the part of the engine's SND interface written in C: sound objects, microphones, volumes |
| glue | `port/glue/snd.c` | the 53 usnd functions the game calls, rewritten: requests, handles, semaphores, jingles, theme |
| interface | `port/sound/r3_sound.h` | banks, events, buses in dB, voices, 3D, listeners, markers |
| backend | `port/sound/sdl3/` or `null/` | the mixing; `port/sound/common/`: reading the banks, PCM and Ubi ADPCM decoders, theme programs |

The game knows no sound files: it sends 32-bit **event identifiers**. An event ("play such a sound", "stop", "draw at
random among…") is resolved in the loaded banks (`FIXE.HXC` always, plus that of the level) down to PCM or ADPCM data.

## Run

### 1. The game's requests

The game compiled with the `sdl3` sound backend (the default one), two listings:

```
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/l07.log \
    R3_NO_VIDEO=1 R3_SOUND_TRACE=1 R3_SOUND_STATS=1
grep -c '^\[sound\] request' $T/l07.log
grep -m3 '^\[sound' $T/l07.log
```

```
628
[sound sdl3] 3D evt 0016000e flags 0x1d audible 1 mics 1 distance 138.5 rolloff 1.0..16.0 floor 0.00 -> gains 0.00 0.00 (object -1.6 68.5 -10.4, mic 26.5 191.6 46.3)
[sound] request evt 0016000e (kind 0) type 0 object 50cefdd0 channel ffffffff -> 2
[sound] request evt ffffffff (kind -9) type 0 object 50cefdd0 channel ffffffff -> -2
```

628 requests in 40 s of title screen. The first two:

* the line `[sound sdl3] 3D` comes from the **backend**: the event `0016000e` is a positioned sound (flags `0x1d`),
  138.5 m from the microphone, whereas its attenuation ends at 16 m: gains 0, inaudible. 3D sound is active by default
  (`R3_SOUND_3D=0` for flat sounds);
* the line `[sound] request` comes from the **glue** (`r3snd_lSendRequest`): event, sound object (a pointer to a
  superobject of the game), result. `-> 2` is the handle of the sound; `-> -2`, a refusal, here for the identifier
  `ffffffff`, the "none" event.

And the music theme:

```
grep '^\[sound sdl3\] .*theme' $T/l07.log | head -3
```

```
[sound sdl3] theme 005b0000: parts chained by the program
[sound sdl3] 1.95 s: theme 005b0000, part 3 prepared
[sound sdl3] 9.18 s: theme 005b0000, part 4 prepared
```

A theme is not a file: it is a **program** (in `drivers/themeprog.hxc`) that chooses the next part; the backend executes
it (`port/sound/common/r3snd_theme.c`).

### 2. From the identifier to the name

`tools/sound/hxread.py` reads the banks without the game. The title screen is the level `menumap`:

```
python3 tools/sound/hxread.py evenements MENUMAP | grep -E '^1:(005b0000|00310001|0016000e) ' | cut -c1-80
```

```
1:0016000e « Play_BAb_ObjectBlowing » jouer  aléa 0.1  f1c 0  f20 1  f24 1
1:00310001 « Play_PTr_ToaJum01 » jouer  aléa 0.1  f1c 0  f20 1  f24 1
1:005b0000 « Play_MIt_Mur_01Flight » jouer  aléa 0  f1c 0  f20 1  f24 1
```

`00310001`, the most requested after "none" (80 times), is a sound of the title screen's scenery (the `PTr` family), and
the theme `005b0000` is, judging by its name, a music for Murfy's flight. The complete thread of a request: an AI
procedure (`fn_p_stSoundProcedureSendRequest`, procedure 754 of lesson 5) → `SND_fn_s32SendRequestSound` in the glue →
`R3SND_…` → the backend, which finds the event in the loaded banks.

### 3. The backend alone: `sndtest`

```
tools/sound/sndtest.sh $T/snd > $T/snd.log 2>&1; echo "code $?"
grep -v '^\s*\[ok\]' $T/snd.log | head -8
tail -1 $T/snd.log
```

```
code 0
=== Mac : /Volumes/r3env/guest-root/Applications/Rayman 3/Data/GAMEDATABIN/World/Sound
Banques (Mac)
  4 banques, 1705 objets
Son PCM mono 11 025 Hz (RS_HelicoStart01.wav)
Son PCM stéréo 22 050 Hz (OI_WheelFistCan.wav)
Son ADPCM stéréo M/S 22 050 Hz, -3,03 dB (MJ_RmDeath01.wav)
Voix ADPCM mono, multilingue (fr) (VO_RmSpeWin02_fr.wav)
Voix ADPCM mono, multilingue (en) (VO_RmSpeWin02_en.wav)
sndtest : 0 échec(s) ; WAV dans /tmp/r3tuto/snd/mac et /tmp/r3tuto/snd/pc
```

`sndtest.sh` compiles `tools/sound/sndtest.c` with the SDL3 backend, decodes reference sounds with the Python reader
(`hxread.py extraire`), then mixes **offline** (without a device) and compares, sample by sample, on the Mac data then the
PC data (80 checks each), and finally opens the SDL `dummy` device. The WAVs produced stay in `$T/snd`: they are sounds of
the game, not files of the repository.

One check, in full:

```
  [ok] 131130 échantillons × 2 can. à 22050 Hz : écart maximal à la référence × -3.030 dB = 0.000975 (unités int16)
```

(131130 samples × 2 channels at 22050 Hz: maximum difference from the reference, in int16 units.)

## Change

The sound `MJ_RmDeath01` is an **M/S stereo** ADPCM: the two coded channels are the sum (M) and the difference (S), and
the decoder reconstructs left = M + S, right = M − S. In `port/sound/common/r3snd_dec.c`, break the reconstruction of the
right channel:

```
sed -i '' 's/r = d->bMidSide ? m - sd : sd;/r = d->bMidSide ? m + sd : sd;/' port/sound/common/r3snd_dec.c
git diff --stat
```

```
 port/sound/common/r3snd_dec.c | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
```

## Verify

```
tools/sound/sndtest.sh $T/snd > $T/snd_mut.log 2>&1; echo "code $?"
grep -n 'ÉCHEC\|échec' $T/snd_mut.log
```

```
code 2
29:  [ÉCHEC] 131130 échantillons × 2 can. à 22050 Hz : écart maximal à la référence × -3.030 dB = 2790.978101 (unités int16)
101:80 vérifications, 1 échecs
130:  [ÉCHEC] 131130 échantillons × 2 can. à 22050 Hz : écart maximal à la référence × -3.030 dB = 2790.978101 (unités int16)
202:80 vérifications, 1 échecs
207:2 vérifications, 0 échecs
208:sndtest : 2 échec(s) ; WAV dans /tmp/r3tuto/snd/mac et /tmp/r3tuto/snd/pc
```

One check fails, on Mac and on PC (the sound files are the same), and only one: that of the M/S stereo sound. The PCM, the
mono ADPCM, the durations, the loops still pass; the exit code (2) counts the failures. Note also what **did not** see the
defect: the theme and the final mix of a list of events ("Mixage d'une liste d'événements", mixing of a list of events,
14 s) check the absence of clipping and the creation of the voices, not the waveform. A test that passes covers only what
it compares.

## Undo

```
git checkout -- port/sound/common/r3snd_dec.c
git status --short
tools/sound/sndtest.sh $T/snd 2>&1 | tail -1
```

```
sndtest : 0 échec(s) ; WAV dans /tmp/r3tuto/snd/mac et /tmp/r3tuto/snd/pc
```

`sndtest` recompiles on each run: nothing else to rebuild. The game executable never contained the change (you did not
rebuild it during this lesson).
