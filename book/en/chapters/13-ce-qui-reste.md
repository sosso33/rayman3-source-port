# 13. What remains open

A book about a project in progress necessarily ends on a list. This one takes up what the documents in `docs/`
themselves say they do not know, or have not verified; it adds nothing to them. It is sorted by nature: what must be
confirmed by playing, what is not understood, what is not done, and what will come after stability.

## To be confirmed by playing

The port was fixed by playing the first levels. Several fixes were verified against the original on snapshots, but
their effect in game remains to be observed over time, and `docs/en/portage_natif.md` marks them "to be confirmed by
playing":

- ledge grabbing, since the fix of the AI's assignment operator;
- the digit score counter and the end-of-level score screen;
- a lum missed on Murfy's first pass, which should be catchable on the next one;
- the end of Intro_10, which requires steering Murfy at the right fork of its graph;
- the black bars and the counter during a cinematic of Intro_15, reported once, not reproduced since;
- cinematic voices too weak in the distance, reported once, not reproduced;
- the water reflection of Intro_15, limited to the objects marked for it: is this also the case in the original?
- the pausing of the musical theme when going to the menu, to be compared with the original.

More broadly, the test of the ten levels from later in the game leaves Rayman motionless. The enemies, the mechanisms
and the cinematics of the greater part of the game have not yet been played in the port.

## What is not understood

**In the code.** The signedness of the `char` type under CodeWarrior, for the cases the bench does not cover. The
last-bit differences between the host's math library and CodeWarrior's (about a hundred calls to `sin`, `cos`,
`atan2`, `pow`…): `docs/en/decompilation.md` notes as early as 4 December that a decision on the math library will be
needed to stay exact from one platform to another.

**In the data.** The exact role of several fields of the sound banks (flags, reals of fixed value); the destination of
the randomness of sound events (pitch, volume, or both); the sequence of the bytecode of themes with several parts;
the left-right order of stereo on Mac; the bank names passed by two AI procedures. In the saves, the bits that describe
the powers and the events seen, and the exact boundary between the environments, deduced from a table but not read in
the code.

**In usnd.** The exact condition for releasing a sound semaphore, and whether a new sound cuts the previous one on the
same channel: two usnd functions that have not been read in full.

**In the Mac port.** The role of the boolean received by the movie playback function, which lives in Zonic's library,
outside the executable.

## What is not done

**The loader.** Only one transition zone at a time; external pointers are restored without the range test of the
original unloading; the sizes in the type table are taken from the Mac for the PC data.

**The PC data.** Settled on 12 December: the game starts on a PC installation. The two texture archives per CD are
joined on the fly into a virtual archive (the "missing" lightmap was in it), the colors are the same as with the Mac
data, and the Bink movies replace the missing Mac movies (`docs/en/portage_natif.md`,
"PC data").

**Memory.** The original's large "binary" block may be less useful with the native loader: to be measured before
touching it. The overhead of the data in 64-bit has not been measured. The Metal driver's memory peak at each load is
unexplained.

**Rendering.** Not writing depth to memory at the end of a pass, to save bandwidth, requires knowing whether the pass
is the last of the frame on its target. For modest machines: internal rendering at reduced resolution, compressed
textures.

**Two globals for one address** remain duplicated: those of the microphones. A function that changed the character of a
microphone would dereference a null pointer.

**The videos.** Check on the original disc the damaged mp3 files of the copy used; build FFmpeg under the LGPL for a
distribution.

**The platforms.** The system layer has only a POSIX backend; Windows and the consoles whose threads go through a
proprietary API are announced in its header, not written. Rendering has only one real backend, Vulkan, proven under
MoltenVK.

## After stability: stay faithful, then offer more

The reference code will stay faithful to the original, bugs included. Improvements will be made **alongside it**,
behind options, and `docs/en/bugs_originaux.md` is written for that: it says, for each error of the original, what was
doubtless intended, and recalls that some errors are compensated for elsewhere.

The 2012 HD versions (PS3 and Xbox 360) were studied read-only, and nothing from Ubisoft enters the repository: the
documents describe the formulas and the organization of the data in their own words.

- **The picture.** `docs/en/shaders_hd.md` lists what a "remaster" mode would ask of the Vulkan renderer: an intermediate
  target whose depth can be read, antialiasing (SMAA, FXAA or MSAA, in place of the consoles' MLAA), dynamic cascaded
  shadows for the characters, bloom, soft particles, image corrections, anisotropic filtering, a free internal
  resolution.
- **Textures and movies.** The HD textures are the same on PS3 and Xbox 360, and the HD movies are in
  1280 × 720.
- **Sound.** The HD samples, of better definition, as an option and by substitution (chapter 10).
- **Names.** The HD levels keep the names of the models, behaviors and states; carried over to the Mac data, they
  already serve the debugging traces (chapter 6).

## The documents do not yet all speak with one voice

While this book was being assembled, a few points appeared where two sources of the project did not agree, or where a
header had aged faster than the documentation: the color order of 24-bit images, the number of theme programs, the
first word of a level's header, the opening of `docs/en/portage_natif.md`, the "null today" backends of
`port/glue/d3d8.c` and `docs/en/son_usnd.md`, the name of the engine's "in game" mode in `src/main/main.c`. They were
settled in `docs/` on 12 December, by going back to the data or the code for each; it is there, and not here, that the
answer must be read.

## The last word

We began this book with an executable from 2004 and a question: can it be rewritten without losing anything? The
project's answer lies in a method more than in a result. Read the assembly, write C that can be read, and never take
that C at its word: compare it with the original, to the bit, first on randomly drawn inputs, then on states taken in
game, then on constructed states, and finally by playing. When the C does something other than the original, it is the
C that is wrong, even when the original seems to have a bug; and when the original has a bug, it is kept, and it is
written down.
