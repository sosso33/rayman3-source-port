# 11. Movies

## What the game asks for

Movies are the most "Mac port" part of the game. The code that starts them (`src/vid/`) is Zonic's: for a named
movie, it looks in the video folder for a file `<nom>_<langue>.smil`, then `<nom>.mov`, then `<nom>.mp4`, and calls
`CQuickTimeUtilities::PlayMovie`, a function of the port's library. That function returns when the movie has ended or
been interrupted by a key or a click.

Movies play at two moments: at startup (the logos of Ubisoft, Feral and Zonic), and **on leaving a level**, when the
AI has recorded a movie to play after it. An AI procedure that would play a movie right away exists, but it is
**empty** in this version.

## Three kinds of files

| Source | Movies | Picture | Sound |
|---|---|---|---|
| Mac `.mov` / `.mp4` | introduction, trailer, logos, small movies | MPEG-4 at 320 × 240 (one logo in Sorenson), the Feral logo at 1024 × 576 | in the file |
| Mac `.smil` | the menu movies and a few others | a `.mov` without sound | one `.mp3` per language |
| PC `.bik` | all the movies, except the two logos specific to the Mac | Bink at 320 × 400, the 4:3 picture in the center, **better than the Mac's** | one track per language |

The `.smil` is a small multimedia description file: it associates a picture and a sound chosen by language. The
project verified that track k of a Bink file corresponds to language k + 1 of the Mac's SMIL files, by correlating the
sound envelopes (0.997 on the diagonal, at most 0.86 elsewhere).

It also found that, in the Mac copy used, the mp3 files of three menu movies have their first 256 kilobytes
unreadable: the decoder resynchronizes further on, and the sound would be offset. It may be a defect of the copy;
`docs/en/portage_natif.md` says that this is **to be checked on the original disc**.

## The port's video layer

The port applies the same architecture as everywhere else (chapter 12): an abstract interface, one backend per
platform.

- `port/video/r3_video.h` defines a **decoder**: open a movie (with, optionally, a separate sound file that replaces
  the movie's sound, and a chosen sound track), pull the frames in `B8G8R8A8` with their timestamp, pull the sound in
  interleaved 16-bit;
- the `ffmpeg` backend relies on the FFmpeg libraries, which read the Mac's MPEG-4 and Sorenson as well as the PC's
  Bink; the `null` backend skips the movies;
- a **common player** (`port/video/common/r3_movie.c`) replaces `PlayMovie`. It reads the `.smil`, **prefers** a
  `.bik` of the same name if it finds one in the PC video folder it is pointed to, displays the picture in the center,
  in the shape of the movie (4:3 for the PC movies, 16:9 for the Feral logo), with black bars.

> **Coming from Unity:** this is the role of a `VideoPlayer` that would render into the main camera's target. The
> player does not draw by itself: it goes through the port's rendering interface, which lends it the whole back buffer
> for the duration of the movie, then gives it back to the game.

### The clock and the sound

A video player needs a clock. The port's is **the sound played**: a frame that is late relative to the sound is
skipped. Without sound, it takes the system clock.

The movies' sound raised a concrete problem. The game's SDL3 backend opens its audio device in a way that refuses any
other stream. Movies therefore have their **own logical device**, opened at the first movie (even before the game's
sound is initialized, since the logos play at startup) and closed with the last. The movies' volume is that of the
game's "sound effects" setting, converted by the same decibel table as the rest of the sound.

When the window loses focus, the movie pauses, sound included, and the clocks are shifted by the duration of the
pause; the click that gives focus back does not skip the movie.

### Interrupting

All movies can be interrupted from the keyboard, as in the original; the port's player accepts the interruption only
after all keys have been released. `PlayMovie` receives a boolean whose role is not known (it is in Zonic's library,
outside the executable); it is false for two logos and true for the third, and the port does not read it.

## A movie in the middle of a game

The complete path was verified in a forest level, with the game's sound running: a movie is requested as the AI
procedure would do it, the level reloads, and on leaving it, the game itself pauses its musical theme then stops it,
the movie starts with its own sound alongside the game's mix, can be interrupted from the keyboard, and the level
starts again with its music.

A licensing remark closes `docs/en/portage_natif.md` on this subject: the version of FFmpeg installed by Homebrew is
built under the GPL. For a distribution, an FFmpeg build under the LGPL, limited to the useful decoders, will be
needed.

## What to remember

- Movies are started by code specific to the Mac port, and play only at startup and on leaving a level.
- Mac and PC have different files; the port reads both, and prefers the PC's picture.
- An abstract decoder, an FFmpeg backend, a common player that draws and is heard through the port's layers.
- The clock is the sound; movies have their own audio device.
