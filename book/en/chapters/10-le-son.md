# 10. Sound

## A decision: usnd is not decompiled

The sound of Rayman 3 goes through **usnd**, Ubisoft's sound engine, written in C++. The game talks to it through a C
interface (`SND_fn_…`) and a few C++ methods. Part of this interface, the part that only reads usnd's structures, is
game code, rewritten in `src/snd/snd.c`. The rest, about fifty functions, is in usnd.

The project took a clear decision: **usnd is not decompiled**. Its interface is kept, as the game sees it, and a
modern audio library takes its place behind it. Before a line was written, two inventories were made
(`docs/en/son_usnd.md`): all the game's calls to usnd, and all the behaviors the player hears.

```text
  src/ (game, including src/snd/snd.c)
      |  53 usnd functions called by the game
      v
  port/glue/snd.c         game-side glue: actor types, actors, channels, handles, semaphores,
      |                   volume lines, jingles, theme, microphones; well-formed objects where snd.c reads them
      v
  port/sound/r3_sound.h   abstract sound layer: banks, events, volumes in dB, voices, 3D, markers
      |
      +--> null/          silence, consistent state
      +--> sdl3/          software mixer (banks and decoders in port/sound/common/, standard C)
```

> **Coming from Unity:** the glue plays the part of the `AudioSource` API and of the mixer groups as your scripts see
> them; the backend is the audio engine underneath. The difficulty is that the game does not merely ask for sounds: it
> **waits** for them to finish, and its scripts depend on it.

## The usnd model, seen from the game

usnd organizes sound into objects that the game manipulates through handles:

- **actor types**: sound effects, voices, music, ambience, menu. Each carries a volume line and about fifteen
  callbacks to the game;
- **actors**, one per sound object (a character, or "no object" for music and menus);
- **channels**, one per pair (object, event type), which carry the sounds in progress;
- **events**, which the game designates by a reference, and which say what to play;
- **semaphores**: at most N sounds of a category at the same time;
- **microphones**, that is, listeners, with their own callbacks.

A request returns a **handle**: a number from 2 up for a started sound, 1 for an executed stop, −2 if nothing was
done. The game then queries the state of the handle: in progress, stopped, unknown.

### Callbacks: usnd queries the game

The opposite direction matters just as much. To place a sound in 3D, usnd asks the game, through callbacks, for the
position and velocity of the object (in 16.16 fixed point), whether the object is audible from a microphone (same
sector, or sector in sound interaction), and what its own attenuation is. One callback is particularly pretty:
**switch 1** asks the game for the **sound material** of the surface touched by the character (ground, wall, ceiling),
and that is how the sound of footsteps changes with the surface.

## What must be preserved

The audible behaviors are many, but a few of them hold up the game's logic:

1. **The end of sounds is awaited.** The AI ("is a voice playing?"), the semaphores and the jingles wait for a sound
   to finish. A pause does not make it finish.
2. **Sounds follow animations.** One sound per pair (object of the animation channel, event type), and several sounds
   at once possible on a channel.
3. **Volume lines** go from 0 to 127, converted to decibels by a table of the game; music is halved during a jingle.
4. **Pauses nest** (menu, loss of focus), and everything stops at a level change.
5. **The musical theme** can be set aside, then restarted.
6. **3D**: position, velocity, objects inaudible outside the sectors in sound interaction, panning cut by some
   cinematics.
7. **Lips** follow the phonemes of the spoken lines.

### The silent backend is not so simple

The first backend plays nothing. But what must it answer when the game asks "has this sound finished?" If the sound
is "in progress until it is stopped", the AI, the cinematics and the jingles stay blocked forever. If it is finished
as soon as it is requested, a test made in the same tick already sees it finished, whereas usnd, which defers playback
to the next synchronization, would say it is in progress. The rule adopted: **a voice is in progress until the
backend's next update**, that is, until the start of the next tick. A variable gives each voice a fictitious duration,
to exercise the waits.

## The banks

`docs/en/son_banques.md` describes the data precisely enough to write a reader, and everything it states is proven by a
reference reader (`tools/sound/hxread.py`) on **all** the banks.

- One `.hxc` **bank** per level, plus one for the fix and two for transitions: serialized objects one after another,
  then an index at the end of the file. Everything is little-endian, and the files are identical on Mac and PC.
- The **sound itself is outside the banks**, in two large files made of RIFF files laid end to end: `Data.hos`,
  16-bit PCM loaded into memory; `Data.hst`, about 500 MB of a 4-bit "Ubisoft ADPCM", read as a stream. In all, more
  than seven thousand distinct sounds, more than eight hours.
- **Events** have only two types in the data: play, or stop. What they target is a sound, a weighted **random draw**,
  a **switch** (the ground material), or a **theme program**.

### Ubisoft's ADPCM

The codec of `Data.hst` is a modified variant of G.721: frames, subframes, an encoder state stored in each frame
header, stereo optionally coded as mid and side. The project read through the usnd code in the Mac fragment, then
**emulated** that code to obtain a reference: the port's C decoder is **bit-for-bit identical** to the emulated
original decoder, on the 5,696 sounds of the file. Along the way, the study found in the original a bound that never
acts, a read past the end of a subframe for the last codes of a sound, and, on Mac only, pairs of samples stored in
reverse order in memory, unless there is downstream processing that the project did not follow.

## Musical themes: a virtual machine

The music of Rayman 3 is not a list of files to loop. A **theme** is a **program**, compiled for a small virtual
machine of usnd: bytecode, a string table, handlers. The instructions are jumps, assignments, comparisons, pushes,
calls to handlers and methods, and an operand can be a resource identifier: that is how a theme designates its
**parts** (pieces of music).

The project had a rare stroke of luck: the Mac version contains, next to the compiled theme manager, its **"editor"
version**, with the **script source in clear text** and the compiled listing, instruction names included. The complete
operation can be read there:

- to play a theme is to hand it to the **theme manager**, which asks the theme for its next part, its volume and the
  duration of its fade;
- at the end of a part, the manager chains the next one **without a gap**;
- to change theme, it does a **fade** (a 100 ms timer lowers the volume down to −25 dB), or waits for the end of the
  current part, depending on the transition;
- when stopping, it plays the **exit part** if the theme has one;
- a **marker** met in the music writes its name into a variable of the manager.

The 803 themes of the levels (264 distinct themes, copied into each bank that uses them) come for the most part from
**one and the same template**: only the identifiers of their parts change, and their size depends only on the number
of parts. About forty are exceptions, written by hand for precise moments (the introduction, the skate, the menus);
the port's virtual machine executes them all as they are.

> **Coming from Unity:** think of an `AudioMixer` driven by a small interactive music script, in the manner of
> adaptive music middleware: a current state, transitions, intro, loop and exit parts. Here, that script is bytecode,
> and the port executes a minimal version of it.

### What the port does with it

The SDL3 backend takes over the role of the theme manager: a single audible theme, a fade or a handover at the end of
a part, an exit part (only eight themes have one), a theme requested during the exit that waits for it to end. A
**minimal virtual machine** executes the initialization of the programs and their requests for parts. The exact
sequence of the bytecode of themes with several parts is still, according to `docs/en/son_banques.md`, to be read.

Three episodes show why it is necessary to go that far:

- on the title screen, without a virtual machine, the music **looped on its one-second introduction**;
- at the start of a level, the theme is requested **twice in the same tick**: without a manager, two pieces of music
  overlapped;
- in Intro_20, a theme, present as two programs, contains a part of **ten samples**; the mixer ended the theme when a part finished before the
  game had supplied the next one. It now returns one frame of silence. Out of nearly eight hundred programs, these are
  the only two with so short a part.

### Markers and the dance

Music markers are not decorative. In the level Menu_00, little characters, the teensies, dance. Their script turns
their channels according to a phase that advances two full turns every eight musical markers. Without markers, the
period stayed at a provisional value, and the dancers turned **eight times too fast**. The backend now returns the
markers of the audible theme, the glue stores them in the slots that the AI reads, exactly as the corresponding usnd
method does, and the dance follows the tempo.

The **phonemes** of the spoken lines go the same way: the last phoneme met is read by the engine to animate the lips.

## 3D

The SDL3 backend positions the sounds, and the gaps with usnd showed up in the cinematics. Three points had to be read
in usnd's code:

- the 3D volume applies only to sounds that carry a certain flag, and the panning only to those that carry another.
  Murfy's lines do not carry the first: they are **never attenuated** by distance. The backend cut them beyond
  64 meters;
- each object can have its own **attenuation**, given by a callback of the game;
- audibility by sector is tested on **all** the microphones.

The voice semaphore, for its part, refuses a line while one of Rayman's voices is in progress, exactly like the
original.

## Finer sound, later

The 2012 HD version has the same banks, the same events, the same recordings, but encoded in ATRAC3 at 48 kHz, from
better-defined sources: the useful band rises to about 15 kHz, against 5.5 or 11 kHz on Mac. `docs/en/son_hd.md`
recommends using it **as an option** and **by substituting only the samples**: the banks, events and themes of the Mac
are kept, and the playback of a sound is replaced by its HD version, after a conversion done once outside the game.
The Xbox 360 version, on the other hand, brings no additional quality.

## What to remember

- The original sound engine is not decompiled: its interface is kept, and a modern backend serves it.
- The game waits for sounds to end; a backend, even a silent one, must hold a consistent state.
- The banks are read and decoded identically to the original, proven on all the sounds.
- The music is a program for a small virtual machine; its markers even drive animations.
- The 3D gaps are read in usnd's code, not guessed.
