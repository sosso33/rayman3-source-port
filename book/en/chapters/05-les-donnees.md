# 5. The data and how they are loaded

## A level is a memory dump

Most modern engines load a level by **deserializing**: they read a file, create
objects, link them together. The Rayman 3 engine does almost the opposite. A level, on disk, is an **image of
the engine's memory** as it was in the tool that built the level: the structures of the world, in
their place, with their pointers. The loader reads this block in one go, corrects the pointers, and the game uses it
**in place**.

It is fast and simple, on one condition: that the machine that reads has the same idea of the size of a pointer,
of the byte order and of the layout of the structures as the one that wrote. This was true for the PC of
2003. It is no longer true for a 64-bit Mac of 2026, and that is what makes this chapter the longest piece of work
of the port.

> **Coming from Unity:** imagine that instead of reading a serialized scene, Unity copied into memory a binary
> snapshot of all its C++ objects and merely glued the addresses back together. That is what this engine does: the loading
> itself comes down to a read and an address correction.

## The zones: fix, level, transition

The data are divided into **zones**, each made of two files:

- the **fix** (`fix.lvl`, `fix.ptr`): everything that is used in all the levels. Rayman himself, his
  behaviors, the camera, the menus, the fonts, the inputs. It is loaded once;
- a **level** (`<niveau>.lvl`, `.ptr`): the scenery, the characters, the scripts specific to the level;
- a **transition zone** (`transit.lvl`, `.ptr`): what passes from one level to the next.

In the `.ptr` files, the zones are numbered: 0 for the fix, 1 for the level, 2 and 3 for the
transition.

### The .lvl and the .ptr

The `.lvl` starts with the number of "external" pointers (those that designate another zone), then comes the
zone itself, read in one block. The `.ptr` says **where the pointers are**: a number N, then N entries of 8 bytes
(the target zone, and the offset of the word to correct in the loaded zone), then entries of 16 bytes for the
external pointers. Correcting a pointer means adding to it the start address of the zone it targets: it is a
**relocation**, like that of a linker.

```text
  fix.lvl  (memory dump)                     fix.ptr  (where the pointers are)
  +----------------------------------+        N
  | ... 0x00001A40 ...  0x0003F210 ..|        (zone 0, offset 0x0124)
  +----------------------------------+        (zone 1, offset 0x0130)
        ^ offset 0x0124                       ...
        value read: 0x00001A40 = an offset in zone 0
        corrected value: start of zone 0 + 0x00001A40
```

The original's loader (`MNC_fn_pcLoadAreaWithAllocator`) does nothing more. It swaps no byte,
even on the Mac: the Mac data were written directly in big-endian.

### The directory read with a cursor

Once the zone is relocated, you need to know where things are. The functions `PLD_fn_vLoadFix` and
`PLD_fn_vLoadLevel` read a small **directory** at the start of the zone, with a cursor that advances word by word:
a pointer to the list of textures, another to the object families, a table of sizes, the level
header, a loading screen path… This directory is tiny: a little over 20 KB for the fix (0.5% of the
zone), less than 10 KB for a level. A handful of structures are **copied** from the zone to globals
(the player's inputs, the fonts, the random number tables, the list of videos…), less than 25 KB per
zone in all. **Everything else is used in place**: 99.5% of the fix, 99.9% of a level.

The project verified this in the most direct way: it relocated a `.lvl` as the game does, then compared the result
with the memory of a snapshot taken in the game at the same place. The two are **identical**, except for the
words the game wrote afterwards (0.3 to 0.6% of the zone, mostly hierarchy links). The zones are
literally the living state of the game.

### What is inside

Measured without types, the zones have a very particular silhouette:

- pointers occupy only about 2% of the bytes;
- **84 to 88% of the bytes** are in long ranges without any pointer: vertices, indices, normals, texture
  coordinates, animation keys, collision trees. This is the "bulk";
- the part dense in structures makes up 12 to 16% of the bytes, that is half a megabyte to one megabyte per zone.

This silhouette will decide the strategy of the port.

## Byte order, the two versions

### Detecting

The Mac data are big-endian, the PC data little-endian. Detection is trivial and verified on
the 476 `.lvl` and `.ptr` files of the two versions: take the first non-zero word among the first two of the
file; it is small in only one of the two orders, and that is the file's order. A fixed signature in the header
of the levels serves as an additional check.

### Swapping, but not blindly

You might think it is enough to swap each 32-bit word. That is false: about **30% of the words** are not
32-bit words. They are 16-bit indices, colors in bytes, strings. Swapping a list
of 16-bit indices like a list of 32-bit words exchanges the indices two by two. The conversion must be
**guided by the types**, which is what `CByteSwap::ApplyTemplate` already did for the Mac's little-endian data.

The Mac itself swaps only the formats that remained little-endian on both platforms: the
`.cnt` archives, the GF images, the sound banks and the saves.

### What really differs between Mac and PC

`docs/en/donnees_jeu.md` established that a single **layout** difference separates the Mac and PC levels: the path
of the loading screen, in the header of each level, is 1,024 bytes on Mac and 260 on PC. The table
of type sizes compiled into the executable (`PLD_g_stBinaryInfo`) is the same in both executables, and
thousands of structures then follow one another without any shift. Everything else is **content** rebuilt for the
Mac: menus in higher resolution, redone geometries, textures divided differently (two archives on Mac,
one per CD on PC), reals that differ in the last digit. One practical consequence: never mix the fix
of one version with the levels of the other.

The data also have their defects. Each Mac level contains a checksum supposed to be that of the fix:
it never is, because the levels redone for the Mac were not brought up to date. The game displays a
message and continues. In the PC data of a level of the tower, a list of collision edges is too short
and the PC game reads reals as indices; the Mac data, redone, are correct. A native loader for the
PC data must bound these indices.

### The other resources

| Resource | Mac and PC | For a portable reader |
|---|---|---|
| `.cnt` archives | same format, little-endian on both | a single reader |
| Textures | two archives on Mac; one per CD on PC, with duplicates | open both and merge, case-insensitive names |
| GF images | same format | a single decoder |
| Sounds | identical byte for byte | read as is (chapter 10) |
| Videos | QuickTime and MPEG-4 on Mac, Bink on PC | a video layer (chapter 11) |
| Texts | Windows-1252 in the fix, on both | no conversion |

File names differ in case from one version to the other: the port opens everything without regard to
case.

## The 64-bit problem

On a 64-bit machine, a pointer is 8 bytes. Any structure that contains a pointer therefore changes
size and layout: its fields are no longer at the offsets written in the file. The 32-bit memory dump
is no longer a valid image of native memory. The project ruled out from the start the idea of keeping the
program below 4 GB to make pointers fit in 32 bits; the decision, written in `docs/en/donnees_jeu.md`,
is to **translate once, at load time**, from the file layout to the native layout,
swapping the bytes in the same pass.

The study of December 9 (`docs/en/portage_natif.md`) weighed three strategies:

| | (a) Translate everything | (b) Hybrid | (c) 32-bit handles |
|---|---|---|---|
| Principle | native copy of each instance, bulk included | bulk left in the buffer, structures with pointers copied in native layout | zones in an arena of less than 4 GB, pointers replaced by offsets |
| Game code | unchanged | unchanged | thousands of accesses to revise |
| Memory | zone copied in full | 12 to 16% more | unchanged |
| Risk | badly bounded bulk | forgotten pointer, but detected | huge difference in `src/` |

The recommendation is (b), and that is what was built.

![Two ways of loading a zone.](figures/fig03-chargement.svg)
<p class="legende">Figure 5.1 — Top, the original's loading; bottom, the hybrid native loader.</p>

## The .ptr, a completeness oracle

To copy a structure in native layout, you need to know its type. To know its type, you need to
follow the pointers from the roots (the directory read with a cursor), knowing at each step which type each
field designates. This is a **typed traversal** of the zone's graph.

The difficulty is to be complete. And this is where the `.ptr` becomes precious: it lists **each** relocated word of
the zone. A correct traversal must therefore satisfy two properties, without exception:

- each word of the `.ptr` falls in a **pointer field** of a typed instance;
- each pointer field of a typed instance is zero, or a word of the `.ptr`.

Only one exception is known: the value `0xcdcdcdcd`, uninitialized memory
dumped as is, to be translated into a null pointer. With this shape check, **no omission goes unnoticed**:
an instance that does not respect it is rejected, and an unclaimed pointer remains counted.

> **Coming from Vulkan:** this is the principle of a validator: a simple, mechanically checkable invariant, which
> reports any fault without your having to guess where it is. Here, the invariant is supplied for free by a
> file that the game's authors had written for a completely different reason.

### What was blocking

The first attempt, with only the layouts of the headers in `src/`, reached just 10 to 18% of the pointers.
The obstacles, in order of effect:

- the **`void *` handles**: nearly 400 of the 1,338 pointer fields in the headers had no type; the real
  type appeared in a comment or in a cast. Twenty-five annotations were already enough to take a level from
  16 to 45%;
- the **polymorphic fields**, which require a discriminant: the object linked to a superobject according to its type, the
  geometric elements according to their type, the AI nodes according to their type, the bounding volumes (sphere or
  box);
- the **array lengths**, absent from the C types. Guessing them from the name is dangerous: a count error
  and a wrong annotation once produced 665,000 false instances, which the shape check immediately
  reported;
- the **partial headers**, with unknown fields that in fact carried pointers.

### The schema, in three waves

The type schema lives in `tools/loader/schema/`, in Python. Each annotation in it cites the game function that reads
the field. `tools/loader/walk.py` applies it to a zone and measures what it reaches.

- **Wave 17**: the fix goes to 100% of its 18,563 pointers; the levels to 99.9%.
- **Wave 18**: 123 zones (fix, 61 levels, their transitions), 99.996% of the 1.8 million relocated pointers,
  no instance rejected. A **reference translator**, `tools/loader/translate.py`, produces the native image and
  verifies itself: translated back to 32-bit big-endian, it gives the original zone again.
- **Wave 19**: the PC data are read by the same schema (a single difference, the path of 1,024 or
  260 bytes), and the loader moves to C.

The work also corrected `src/` without changing its PowerPC assembly: unknown fields named, a player
input structure longer than its header (the fix copied 6,876 bytes of it into a global that was
only 5,848, an overflow that showed only in native), AI variable buffers rearranged.

## The C loader

The native loader (`port/loader/`) uses only the standard C library. It is largely **generated**:
`tools/loader/gen_loader.py` compiles the schema and the two layouts (that of the file, and the native one for ARM64
or x86-64) into tables of types and fields, plus some twenty rules written by hand for the annotations that
require a calculation (`r3_loader_rules.c`). If a Python rule changes, the generation stops and names the C rule
to review.

Its operation follows strategy (b):

1. the zone's **buffer** keeps the offset of each byte; its scalars are swapped according to their type if
   the byte order of the file is not that of the host;
2. each instance whose native layout differs (any structure that carries a pointer) is **copied**
   field by field into an arena, and its bytes in the buffer are set to zero;
3. a **table** "file offset → native address" retargets all the relocated pointers, including those that
   point inside a structure.

It is verified at three levels: its image is compared **byte for byte** with that of the Python translator on the
62 Mac zones and the 62 PC zones (under AddressSanitizer and UBSan); the Python translator was itself compared with the
rppc snapshots; and the native game runs on it. It loads the fix in some fifty milliseconds, the
largest level, transition included, in less than one hundred.

### Plugging the loader into the game

In wave 20, the loader was plugged into the native game, under `R3_NATIVE`, without changing the PowerPC assembly:
the cursor readers keep a cursor that is a file offset, but read a pointer through the table;
the structures copied to globals are copied at their native size; the header path is 1,024 or 260
bytes depending on the version.

There remained the touch-ups that the game makes **in place** after loading, and that have to be redone on the
native structures:

- the **sound events**: some fields contain, in the file, a 32-bit identifier that the game
  replaces in place with the address of the event, based on offset tables absent from the `.ptr`. In 64-bit,
  the address no longer fits in the field: these fields had to be widened (an identifier / address union) and the
  tables translated;
- the **external pointers** of the level, written into the transition and into the fix, and restored on unloading;
- the **design variables** of the AI (chapter 6), whose offsets, read from the file, assumed
  4-byte pointers: their buffers are rearranged variable by variable.

### What the game revealed

The shape check guarantees that each pointer is found. It does not guarantee that each byte of the **bulk** is
swapped according to the right type. Several defects appeared only when playing, and all look alike:

- two arrays of the collision tree (a 16-bit array, a list of indices packed on one or two bytes)
  had no length in the schema; their bytes were swapped in words of 4 on the Mac data.
  Effect: a read and a write outside an array in the camera collision, and a crash a few
  seconds after the title screen;
- the vector arrays of the AI variables were stored one real per 8-byte word, whereas the game reads
  three contiguous reals. Effect: each vector was read as (X, 0, Y), and yellow lums floated in the sky
  of Intro_15.

Each time, the correction went into the Python schema, the reference translator and the
C loader alike, and the byte-for-byte comparison was redone.

## Saves: another format

Saves (`.sav`) are not memory dumps. `docs/en/format_sauvegarde.md` describes two layers:

- a layer of **encryption and compression**: a key drawn at random on each write, rotated by a few
  bits before each byte and combined by exclusive or; then packets that alternate ranges of zero bytes and
  ranges of bytes written backwards. With the same key, the same content gives exactly the same file again;
- a **content**: a 232-byte header (name of the level to resume, scores, environment reached), the game
  options, then a list of declared fields.

The Mac port keeps the PC format, in little-endian, with two exceptions (vectors and very short
names) that do not affect real saves: they have the same bytes on Mac and on PC.
`tools/savetool.py` reads them, rewrites them to the exact byte, and allowed a telling test: a save modified
to resume in the fourth world, which the original game listed, loaded, and launched in the right level. The bits
that describe the powers and the events already seen remain to be identified.

## What to remember

- A level is a dump of the engine's memory; the loader relocates the pointers and the game uses it in place.
- The Mac data are big-endian, the PC data little-endian; a single layout difference separates them.
- In 64-bit, any structure with pointers changes shape: the port translates at load time, structures copied
  and bulk left in place.
- The `.ptr` lists each pointer: it makes the typing verifiable, and therefore complete.
- The bulk has no oracle as strong; its type errors were seen by playing.
