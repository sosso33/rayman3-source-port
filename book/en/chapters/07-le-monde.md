# 7. The world, the characters, the camera

## Everything is a superobject

The world of Rayman 3 is a **tree**. Each node is a *superobject* (`HIE_tdstSuperObject`), and a
superobject does almost nothing by itself: it carries a **type** and a pointer to **the linked object** (a
character, a sector, a geometric object…), it has a parent, siblings and a list of children, a **local
matrix** and a **global matrix**, bounding volumes (one for display, one for collision), a mask
of draw modes and flags.

> **Coming from Unity:** a superobject is very close to a `GameObject` with its `Transform`: a position in
> a hierarchy, a local matrix and a world matrix, and a main component. The difference is that it has only
> one "component" (the linked object, designated by its type), and that this component, when it is a character, itself
> carries a dozen blocks.

Two subtrees matter more than the others. The **dynamic world** gathers everything that moves: the
platforms at the head, then the actors, including the characters and the camera. The **sectors** divide the static
space of the level. Chapter 4 showed how the tick walks through the dynamic world: the platforms
first, then the rest, stacking the matrices along the tree.

## The sectors

A level is divided into **sectors**. Each sector knows which characters are in it, which static lights
illuminate it, which neighboring sectors are visible from it (its "graphic neighbors"), with which
sectors it is in activity or sound interaction, at what distance the view stops (its far plane) and which
type of camera it prefers. A sector also has an **activity**: the characters of inactive sectors are not
processed, and the temporary objects in them are deleted.

At each tick, each character tests whether it has changed sector. When the main character changes
sector, the engine reinitializes the sectors that are not in the activity list of the new one. The display, for
its part, starts from the camera's sector and sends its graphic neighbors.

This division explains two defects of the native port, both stemming from the same cause: a **partial view**
of the sector. The original code often accessed the sector through homemade structures that described only the
useful fields, the rest being filled with "unknown" bytes. In 32-bit, these views lined up. In 64-bit, the
sector's pointers grow, and a view that skips unknown bytes reads in the wrong place:

- the **far plane** of a sector was read in the lower half of a pointer, which gave a distance
  of about −0.03 instead of 0 ("no limit"). The neighboring sectors and their characters, eliminated by the visibility
  test, appeared only at the last moment;
- the **number of graphic neighbors** was read in the list of static lights: zero neighbors. Now Murfy, when
  he flies, catches the lums (the objects the player collects) by looking for "the nearest character"
  in his sector **and its neighbors**. Looking only at his own sector, he missed most of the lums
  stored in a neighboring sector.

In both cases, the correction replaced the partial view with the real structure, with a static assertion,
without changing the PowerPC assembly. The project drew a rule from it: a single definition per structure, and partial
views replaced one by one with typed fields.

## The characters: an engine object and its blocks

A character is an **engine object** (`tdstEngineObject`), divided into blocks that each module reads in its own way:

| Block | Contents |
|---|---|
| standard game | family, model, identity, customization bits and flags (frozen, no mechanics, destroyed at end of action…) |
| 3D data | current state, family, object tables, channels, animations |
| dynamics | the mechanics: speeds, forces, mechanical identity card, collision report |
| brain | the AI mind (chapter 6) |
| camera information | parameters and working data, for a character that is a camera |
| collision set | the detection zones and their activation lists |
| path, light, sound, microphone, sector | the waypoints followed, the light carried, the attached sounds, the listener, the current sector |

### Families, states, animations

The characters of the same **family** share their **states**. A state designates an **animation**, and
transitions to other states. An animation acts on **channels** (roughly the bones of a skeleton), and at
each frame, an **object table** says which geometric object to display on each channel. The `PLA` module reads
the animation, interpolates between the keys, handles the secondary animations; `MOR` does the morphing from one object to
another. Animations can carry **events**: a sound to play, a "user event" that the AI
reads (this is how the Hoodlums know when to fire), a cutscene marker.

### The "always" objects

Some objects do not exist at load time: a projectile, the fists that Rayman throws. The engine creates them
during play from a model, in a pool of so-called "always" objects. On creation, it copies blocks
of the model. This is where a hard-coded 68-byte copy turned out to be wrong in native: it stopped in the
middle of the pointers of the collision set. The first fist thrown after loading touched the scenery, the
following ones went through it, up to 18 meters beyond the stained-glass windows of the Intro_17 tower. The copy now uses
the real size of the structure, and three other copies of the same kind were corrected at the same time.

## The mechanics

The **mechanics** of a character are chosen by its mechanical **identity card**: a type, which designates a
dynamics function in a table, and parameters. Each tick, the function receives the character's
dynamics and the useful time elapsed, in seconds. The `MEC` module handles the obstacles there: the ground, the walls, the
ceilings, the cliffs, climbing, swimming.

An example with numbers, because it shows what is expected of a faithful engine. When Rayman glides (his
"helicopter" flight), gravity is zero and the vertical speed is brought at each step toward −4 m/s, with a
geometric decay of the difference (the factor, 0.95, comes from the fix). In the port, Rayman barely fell:
−0.20 m/s at 60 frames per second. The "speed" field that the AI reads was taken from the dynamics at a 32-bit
offset, and in native, a pointer placed before it shifted it by 4 bytes: the vertical component read was the
horizontal speed. After correction, the measured speed converges to −4.0 m/s, as in the original.

## The collisions

The static geometry of a level is stored in an **octree**: a tree that divides space into cubes, each
leaf listing the faces it contains, with indices packed on one or two bytes. The characters
test their **spheres** against the faces and the edges. The obstacles met during a tick are stored
in a static table of at most 75 elements, shared with the camera collision.

Around each character, the **collision set** describes detection **zones**, which the code sorts into
four kinds (ZDD, ZDE, ZDM and ZDR) and activates or deactivates according to the state. A fist, for example, marks one
of its
zones as deactivated on its return; this was precisely what the 68-byte copy did not reset.

Surfaces have a **game material**, which combines a collision material and a sound material. The latter
serves the sound: it is what chooses the noise of footsteps according to the surface touched (chapter 10).

## The waypoints and the graphs

Scripted movements follow **waypoints** linked in **graphs**. The Hoodlums find
their way by a shortest path in a graph. Murfy's flight in Intro_10 follows a graph of 143 nodes, and
his lines, the tutorial texts and the closing cutscene are triggered by the **types** of the nodes he
passes through.

There too, the native build stumbled on a view: two AI functions read their first argument as a list of
types, whereas it is a graph. In 32-bit, the offsets coincided; in 64-bit, the type of each point was
always zero. No more spoken lines, no more texts, and the end of Intro_10 never came.

## The camera is a character

The Rayman 3 camera is not a separate object: it is a **character** (`StdCamer`), with a family, an
AI and behaviors. Its behaviors carry names like `CHR_Mario` or `ODA_Mario` (the camera that follows
Rayman from behind) and `ODA_Look` (that of the look-around key). The `CAM` module provides it with
what no script can do alone: the angle constraints, the speeds, the avoidance of obstacles by the
camera, and several "shooting" camera modes.

Above it, in each level, an invisible character, the **director** (`ODA_Director`), can impose
its will: it forces the camera during certain sequences, and keeps the counter of the cutscenes in progress
(chapter 6). Finally, a **cutscene** can directly impose a matrix on the active camera; a negative
scale on the X axis of this matrix requests a mirrored image. The engine even keeps, in its debug
keys, the possibility of typing "reverse" on the keyboard to invert the mirroring of all the cameras.

It is this chain that froze the Intro_15 camera in the port: the director, misled by an inverted
condition, never left its effect rule and imposed its camera at each tick (chapter 3). To track this
kind of problem, the port writes, on request, a line at each change of behavior of each actor,
with the flags and the variables of the camera (`R3_TRACE_CAM=1`).

## The cutscenes

A cutscene (`CINE` module) is a set of **animated actors**, with start and end sounds. The
opening cutscenes of Intro_15 follow one another in sequences, launched by launcher characters; the
last one has no camera channel, and it is the AI (the director and Murfy) that holds the camera during that time.
The **voices** are lip-synchronized by **phonemes**: the sound of the spoken line carries markers, and the
engine reads the last phoneme met to choose the mouth to display.

## The effects

The particles and the small 2D effects go through the `AGO` module, in three generations visible in the code:
creation functions per particle type, a block allocator with handles (`AGO2`), and C++ classes
(`AGO3`), some thirty of them, each with its processing, display and destruction methods. The sparks,
the smoke of the fists, the crosshairs on targets, the "+10" display and the score counter are among them. The surface
effects (water, fire, grass) are other C++ classes, rewritten in C with their method tables.

The port showed that these classes also had their original bugs. The smoke of the fists stores its sprites
with an index taken modulo 64, whereas it has only 50 of them per side: the last ones fall outside the object. In native,
with objects laid out differently, this write overwrote the method table of the neighboring object, and the game
crashed. In native, the indices wrap
modulo 50; the reference code keeps the modulo 64 (`docs/en/bugs_originaux.md`).

## Saving and restoring during play

The `SAI` module saves and restores engine values at precise moments: on loading a level, on the
player's death. Its entries
designate any field and copy a number of raw bytes from it; in 64-bit, the size changes when the targeted
field is a pointer, and the loader must know this.

## What to remember

- The world is a tree of superobjects; the dynamic world is walked at each tick, platforms first.
- The sectors divide space, decide what is active and what is visible.
- A character is an engine object made of blocks: standard game, 3D, dynamics, brain, collision, sound…
- The camera is a character with an AI; a director and the cutscenes can impose it.
- Partial views of structures, correct in 32-bit, were the first source of errors in the native build.
