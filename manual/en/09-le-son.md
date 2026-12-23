# 9. Sound

*[Version française](../09-le-son.md)*

← [Contents](README.md) · previous: [Rendering](08-le-rendu.md) · next: [Input, options and window](10-entrees-options-fenetre.md)

---

## In short

The sound of *Rayman 3* is entrusted to a separate Ubisoft engine, **usnd**, written in C++. The game talks to it
through a C interface and through a few methods of its classes. The project decided **not to decompile usnd**: its
interface is kept as the game sees it, and a modern audio library is put behind it.

The game never asks "play this file". It sends **events**: a Rayman footstep on grass, a line from Murfy, the musical
theme of a level. Each level's sound **banks** say what each event does: play a sound, draw one at random among several,
choose according to the ground material, start a theme. The sounds themselves are in two large separate files, one
uncompressed, the other compressed with an in-house codec.

The **music** is the most surprising part: each theme is a small **program** compiled for a usnd virtual machine, which
chooses the next part, chains without a gap or fades from one theme to another, and emits tempo markers. The game
listens to these markers: characters dance to them.

The port wrote an **SDL3** backend: a software mixer, a decoder bit-identical to the original's, the theme machine, 3D
sound, the markers. It had to rediscover behaviors that the game expects without saying so: the AI logic waits for
certain sounds to end, and a line of dialogue or a cutscene can stay stuck if the sound does not "finish" as it does in
usnd. The same backend is used on the PS Vita.

The sound files are **identical byte for byte** on Mac and on PC. The HD version on PS3 has the same sounds recorded at
a better definition; they could be used later, as an option.

## In detail

### The architecture

`docs/en/son_usnd.md` ("Architecture"):

```
src/ (game, including src/snd/snd.c: the part of the SND interface already written in C)
  │  53 unwritten functions: SND_fn_…, C++ methods, volume modifiers
  ▼
port/glue/snd.c         game side: actor types, actors, channels, handles, semaphores,
  │                     volume lines, jingles, theme, microphones
  ▼
port/sound/r3_sound.h   abstract sound layer: banks, events, buses in dB, voices, 3D,
  │                     listeners, markers
  ▼
port/sound/<R3_SOUND>/  backend: sdl3 (the build's default) or null (silence, state kept)
```

Outside a backend, no code calls an audio API. The contract of `r3_sound.h`: all functions are called by the game
thread; volumes are in decibels (0 full volume, −100 silence); positions in meters, Z up; a backend may ignore what it
cannot do, but must keep the state of the voices consistent, because the game waits for sounds to end (file header).

### The usnd model as the game sees it

`docs/en/son_usnd.md` ("The usnd model, seen from the game"):

| usnd object | role |
|---|---|
| `CLinkTypeActorCont` | singleton: tree of actor types |
| `CLinkTypeActor` | type of sound object (effects, voices, music, ambience, menu), with a volume line and 15 callbacks |
| `CLinkActor` | one actor per sound object (the superobject, or −1 for "no object") |
| `CExtraEventActor` | channel of an actor, key (channel object, event type); carries sounds in progress |
| `CEventResData` | the event; the game designates it by a pointer returned by `SND_fn_pstGetBlockEventFromId` |
| `CSoundSemaphore` | at most N simultaneous sounds |
| volume modifiers | volume 0 to 127, converted to dB by the table `SND_g_a_xIntToDecibel` |
| `Jingle` | while it plays, its line is halved |
| microphones | listeners, with 17 callbacks from the game |

The **handles** come from a counter that starts at 2. A request returns the handle of a started sound, 1 for an executed
stop event, −2 if nothing was done. States of a handle: 0 in progress, 2 stopped, 3 unknown type or actor. Event types
read by the game: 0, 2, 3, 4, 6 play; 1 stop; 5 stop everything; 7 and above no effect (same section).

The word at +0x24 of `CExtraEventActor`, named `lPaused` "assumed" in `src/snd/snd.h`, is in fact the **event type** of
the channel: `SND_fn_s32GetSoundHandleState` therefore looks only at channels of type 0 (same section).

In the opposite direction, usnd calls the game: 15 callbacks per sound object (position and velocity in 16.16, ground
material for the choice of footstep sound, audibility, attenuation specific to the object…) and 17 per microphone
("The other direction").

### The behaviors to preserve

`docs/en/son_usnd.md` ("Behaviors to preserve"):

1. **the logic waits for sounds to end**: the AI, the semaphores and the jingles wait for a sound to finish; only
   channels of type 0 count; a pause does not make the sound finish;
2. **sounds synchronized with animations**, one sound per (channel object, event type); switch 1 chooses the ground
   material;
3. **volume lines** from 0 to 127, music halved during a jingle;
4. **nested pauses** (menu, loss of focus) and **general stop** at level change;
5. **musical theme** set aside then restarted (procedures 752 and 753), forgotten when a bank is unloaded;
6. **3D**: position and velocity through the callbacks, object inaudible outside the sectors in sound interaction,
   attenuation from 8 to 64 by default, panning turned off and back on by cutscenes;
7. **lips** through phonemes; menu sounds without an object;
8. **empty behaviors of the Mac port**, kept empty: Doppler, stereo, music fade, volume of an event.

**The silent backend.** Rule adopted: a voice is "in progress" until the next update of the backend, called at the start
of `fn_vEngine`. "In progress until stopped" would block the AI and the cutscenes; "zero duration" would make a test
done in the same frame as the request fail ("Null backend: choices").

### The banks

`docs/en/son_banques.md`, study of 2026-12-10, proven by the reference reader `tools/sound/hxread.py` on all the banks:

| file | content |
|---|---|
| `<NIVEAU>.HXC` (60) | bank: events, sound descriptions, randoms, switches, programs |
| `<NIVEAU>.BNH` (60) | text manifest, not needed by the game |
| `TRANS/SWAMP_60.HXC`, `TRANS/SWAMP_83.HXC` | transition banks |
| `Data.hst` (510 MB) | 5,696 Ubi ADPCM RIFF "WAVE" files placed end to end, streamed |
| `Data.hos` (41.7 MB) | 1,817 16-bit PCM RIFF files, loaded in memory |
| `drivers/themeprog.hxc` | theme manager |
| `drivers/themeprog.hxb` | the same thing in an "editor" version: script **source** and compiled listing |

* the `.hxc` container: objects serialized one after another, then an index at the end of the file; everything is
  little-endian. 61,613 objects in 63 banks, all split out and all their links resolved; 98.7% understood field by field
  (§ summary);
* the 7,513 distinct sounds decode, that is 8.4 h of sound;
* events: only two types in the data, "play" (9,969) and "stop" (706);
* the family and actor banks of older versions were merged into the level's bank: a name that cannot be found must be
  silently ignored; a level event may also exist in `FIXE` (493 cases, same bytes): the identifier is global (§1);
* **Mac and PC**: the 122 `.hxc`, `.bnh`, `Data.hst` and `Data.hos` files present on both sides are identical byte for
  byte, as is `drivers/themeprog.hxc`; only `themeprog.hxb` exists on Mac alone, and the PC game works without it
  ("Mac and PC", verified on 2026-12-10).

### The Ubi ADPCM codec

A modified G.721 (usnd class `TAdpcm`), read in the Mac fragment (`GetDataSample__6TAdpcm` 0x20e680,
`Decoder__6TAdpcm` 0x20f900, `unpack_input_mac` 0x210220, `my_g721_dec_mac_nonASM` 0x210370) then executed by emulation.
The project's decoder (`tools/sound/ubiadpcm.c`) is **bit-identical** to the emulated original code, and recovers the
encoder state stored in 99.5% of the frame headers (`docs/en/son_banques.md` §3.2). The backend's streaming decoder is
identical to `ubiadpcm.c` on the 5,696 sounds of `Data.hst`, read in pieces (§6.1 bis).

Peculiarities of the original (§7, carried over to `docs/en/bugs_originaux.md`): one bound of the a1 coefficient never
acts; the last 2 to 4 codes of a sound may be read beyond the subframe; the first sample of each channel is replaced by
a header word (0 in practice); on Mac, the order of each pair of samples is reversed in memory, "unless there is
downstream processing, which was not traced".

### The musical themes

A theme is a `CProgramResData`: a header, **bytecode** for a small usnd virtual machine, and a string table. An
instruction is a 16-bit opcode followed by typed operands; a "literal uuid" operand designates a resource, and this is
how a theme designates its parts. About forty opcodes; the listing in `themeprog.hxb` gives their names
(`docs/en/son_banques.md` §4.3).

**The theme manager** (`drivers/themeprog.hxc`, source of about 300 lines in clear text in `themeprog.hxb`): an actor
`Themeactor` carries two variables, the manager program and `sMarker`. A theme being played announces itself to the
manager, which asks it for its next part (`GetNextPart`, with a transition type: fade or end of part), its volume and
its fade duration; it plays the part and chains the next one without a gap; to change theme in fade mode, a 100 ms timer
lowers the volume in steps; `OnStop` plays the exit part (`GetOutroPart`) if it exists; a marker that is reached writes
its name into `sMarker`.

There are 804 programs: 803 level themes, spread over 59 banks (264 distinct themes, copied into each bank that uses
them), and the manager. Most themes come from the same template: 809 bytes for 1 or 2 parts, then 148 more per part (3,029
bytes for 17 parts); from one program to another of the same size, only the part uuids and one parameter byte change,
"probably the transition type". 664 programs follow this template, 97 a 661-byte variant with one part, and 42 are
written by hand, from 3 to 18 KB (Intro_10 to Intro_20, Sk8, Menu_00, Staff, Tower_40); the port's machine executes them
all as they are (§4.3, recounted on 2026-12-12).

**In the SDL3 backend** (§4.3 and header of `r3_sound_sdl3.c`): `GetNextPart` is executed by
`port/sound/common/r3snd_theme.c`; only one theme is audible; a theme requested while another is playing waits, mute but
"in progress" for the game; fade or handover depending on the transition. The **exit part** has been done since
2026-12-11: `GetOutroPart` is empty in 795 themes, and 8 (Ship_Map, Swamp_60) create an exit; verified by `sndtest` on
Swamp_60 (silence 7.1 s after the stop).

Three cases taken from the game (`docs/en/portage_natif.md`, "First games played" and
"Level start theme played twice"):

* at the start of a level, the theme is requested twice in the same frame; without a manager, two pieces of music
  overlapped;
* at the start of Intro_10, the same theme is requested by the engine then, 0.04 s later, by the AI: its opening was
  heard twice. The usnd manager has no "same theme" case, and "in the original, nothing therefore guarantees a single
  opening". The port deliberately departs from it: a theme requested again on the same channel less than 2 s after its
  start keeps the instance that is playing; later, it restarts as in the original;
* a theme in Intro_20, present as two programs, contains a part of 10 samples. The mixer ended the theme when a part finished before the game
  thread had prepared the next one; it now outputs silence for the duration of one frame. Of the 799 theme programs
  listed at the time (803 recounted since), these are the only two with such a short part.

### The markers

* **Musical.** A marker slot is 40 bytes in the data: a 32-byte name, a pointer to a buffer, a size.
  `CMusicMarkerNotifTarget::fv_vVarChanged` (0x1e6ab0) fills each slot whose name is a prefix of the marker (case
  ignored), and the last one always receives the last marker. In the native port (2026-12-11), the backend returns each
  cue of the audible part, the glue rewrites this function, and the loader copies the slot's name as a string. Example
  from Menu_00: slots "MBack", "MFore" and a last one without a name (`docs/en/son_usnd.md`, "Markers"). This is what
  slowed the Teensies down to their true tempo (chapter 7).
* **Phonemes.** The letters of the voices are used for lip synchronization (chapter 6).

### The SDL3 backend

Header of `port/sound/sdl3/r3_sound_sdl3.c` and `docs/en/son_banques.md` §6.1 bis:

* output: one SDL stream on a device, 32-bit float stereo at 44.1 kHz, filled in SDL's audio thread;
* one voice = one streaming decoder (PCM or Ubi ADPCM) on the compressed bytes kept in memory;
* linear resampling from 11,025, 22,050 or 44,100 Hz, with the playback factor (event randomness × object coefficient);
* gain = sound × bus × 3D (linear attenuation between the object's distances, balance from the direction seen by the
  nearest listener); immediate stop faded over 256 samples, soft stop over 0.5 s;
* loops without a gap; no I/O and no allocation in the audio callback;
* common part (`port/sound/common/`: banks, decoders, event resolution, themes) in standard C only, reusable by another
  backend.

**On the PS Vita**, it is the same file: `tools/native/build_sdl3_vita.sh` builds the official SDL3 reduced to sound,
and files go through the port's system layer (`docs/en/portage_natif.md`, "The game on Vita"). Its cost was measured there:
1.59 ms per frame at the Wood_10 bench, mostly because the backend cleared up to 1 MB of data from finished voices at
each frame. Once this clearing was limited to what is necessary, sound costs 0.37 ms, and the rest of the engine gained
too, since its cache was no longer flushed (same document, "render thread", test17 and test18).

The **voice language** is set by the glue from the Mac port's language code (01 fr, 02 de, 03 it, 06 es, otherwise en)
(`docs/en/portage_natif.md`, "SDL3 sound connected").

### 3D

3D sound is **active by default** in the SDL3 backend: without it, all positioned sounds played at full volume
everywhere (`docs/en/portage_natif.md`). Three differences were then fixed (same document,
"Cinematic voice silent at a distance"):

* `CWavResObj::f_vSet2DParams` (0x26cd30, same test on PC) applies the 3D volume only to sounds with flag 8 and panning
  only to those with flag 0x10: voice lines (flags 0x16 or 0x6) are **never attenuated**; the backend cut them off
  beyond 64 m;
* the attenuation specific to the object (callback 13) was ignored;
* audibility is tested on all the microphones (callback 12, 0x1e5b30).

Distant cutscene voices were **confirmed by playing** on 2026-12-13 (same document, "Games played").

Only one microphone in practice, the camera's (`docs/en/son_usnd.md`, "Mics"). Flag 0x20 is the 3D pitch (Doppler) on
Mac, applied unconditionally on PC (`docs/en/son_banques.md` §9).

### The move to 64 bits

Sound objects now travel as pointer-sized integers in all the game's callers and callbacks; the event reference, stored
in 4-byte slots, is recovered by the glue from its low 32 bits (`docs/en/son_usnd.md`, "64-bit port"). The event
identifiers of the non-relocated tables are replaced by addresses after the banks are loaded (chapter 3). The condition
"is this sound playing?" no longer truncates the address (chapter 4).

A decompilation difference in `fn_vPlayEvent` (sound types 0 and 2 inverted) and the rewriting of `mfn_bSoundPlaying`
(0x1eaa00) from the original are told in chapter 6; the semantics of the latter are "established" in
`docs/en/son_usnd.md`.

### The HD sounds

`docs/en/son_hd.md` (PS3, 2026-12-11): the `.HX3` banks are the Mac banks exported for the PS3, big-endian, with the sounds
in **ATRAC3** at 48 kHz. They are the **same recordings** (same duration to within one frame for 7,480 sounds out of
7,497, correlation 0.99), from sources of better definition: useful bandwidth of about 15 kHz against 5.5 or 11 kHz on
Mac. The HD signal has reversed polarity. The trade-off: perceptual coding at a modest bit rate.

The document's recommendation: **usable as an option**, by substituting only the samples (the Mac's banks, events and
themes kept), preferably by conversion at import into a user cache, with corrections (leading samples removed, cut to
the Mac length, polarity inverted, gain per sound). The HD data cannot be distributed: it would only be an import from
the user's copy.

The Xbox 360 version (`docs/en/son_hd_xbox360.md`) has the same recordings in XMA2, but at the Mac's sample rates: **no
bandwidth gain**. The PS3 remains the source for an "HD sounds" mode; the Xbox serves as an intact reference for the
metadata. The 2003 Xbox brings nothing either: the Mac's sample rates according to the file sizes ("estimate"), and
sounds compressed where the Mac has them uncompressed (`docs/en/xbox_2003.md` §4).

**None of this is done**: the data packs keep the Mac's sounds in all their profiles, "HD sounds: to come"
(`docs/en/packs.md`). They are excluded from the Vita pack: 2 MB of sounds would become 8 to 9 MB, for the console's
speakers (`docs/en/pack_vita.md`, "Ruled out").

## Where it lives

| | |
|---|---|
| the SND interface on the game side | `src/snd/snd.c`, `src/snd/snd.h`, `src/ai_engine/soundobj.c`, `ms.c`, `events.c`, `lips_v7.c`, `src/gam/gam_sound.c` |
| the usnd glue | `port/glue/snd.c` |
| the layer and the backends | `port/sound/r3_sound.h`, `port/sound/common/` (`r3snd_bank`, `r3snd_dec`, `r3snd_res`, `r3snd_theme`), `port/sound/sdl3/`, `port/sound/null/` |
| the readers and tests | `tools/sound/hxread.py`, `ubiadpcm.c`, `sndtest.c`, `sndtest.sh`, `hx3read.py`, `hxxread.py` |
| the variables | `R3_SOUND` (at build time), `R3_SOUND_LANG`, `R3_SOUND_3D`, `R3_SOUND_MIXBLOCK`, `R3_SOUND_NULL_MS`, `R3_SOUND_STATS`, `R3_SOUND_TRACE`, `R3_TRACE_MARKERS` |
| sound on Vita | `tools/native/build_sdl3_vita.sh` |
| the findings | `docs/en/son_usnd.md`, `docs/en/son_banques.md`, `docs/en/son_hd.md`, `docs/en/son_hd_xbox360.md`, `docs/en/portage_natif.md` |

## What is not established

* **Several fields of the banks** have no known effect: flag 4 of the sounds (8: 3D volume, 0x20: 3D pitch, and 0x10: panning,
  are established, `docs/en/son_banques.md` §2), two reals of the sounds, two fields of the events, first real of the
  randoms; is the events' randomness a pitch, a volume, or both? (§8).
* **The course of `GetNextPart`** for themes with several parts has not been read by hand; the theme machine executes it
  as it is, which removes the obstacle (§4.3).
* **The left/right order of stereo on Mac** (§7, §8).
* **The bank names of AI procedures 781 and 782** have not been read.
* **The fine behavior of usnd**: whether a new sound cuts the previous one on the same channel, the exact condition for
  releasing semaphores, the call of the end function on stop, voice stealing (`docs/en/son_usnd.md`,
  "Differences and uncertainties").
* **The exit of a theme during the general pause** continues; nothing indicates that the original paused it, left as is
  (`docs/en/son_banques.md` §4.3).
* **The HD sounds**: listening not done; flag 4 and bit 0x10 added by the HD data, meaning unknown; delay of the XMA
  decoder to be measured again if the decoder is changed (`docs/en/son_hd.md` §7, `docs/en/son_hd_xbox360.md` §7).
