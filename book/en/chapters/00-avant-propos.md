<div class="titre">

# The Rayman 3 engine, read and rebuilt

<p><strong>The Mac version 1.0.2 (PowerPC), its functional decompilation and its native port</strong></p>
<p>A book for developers, to be read in order</p>
<p><em>Draft of 2026-12-12</em></p>

</div>

<!-- TDM -->

# Before you start

## Who this book is for

You write games or tools. You probably know Unity, you have written C and a little
C++, you have already pushed triangles through OpenGL or Vulkan, and perhaps read a few lines of
assembly. You have never opened a 2003 engine from the inside, and you would like to understand how
one is rebuilt: not the list of its file formats, but the way it is put together, and what it takes
to make it run again, identically, on machines its authors never saw.

This book follows one game, *Rayman 3*, in one precise version: the one Zonic ported to the Mac at the end of 2003,
updated to 1.0.2. It tells how the rayman3-source-port project read its PowerPC executable, rewrote it in C
function by function, proving each time that the C does exactly the same thing, then took that C out of its
cocoon to turn it into a native 64-bit program, with Vulkan rendering, SDL3 sound and movies decoded by
FFmpeg. That program is what the book calls the **native port**. It is not a static recompilation:
no machine code is translated automatically; it is the rewritten C that is compiled.

## What this book is not

This repository also has a **manual** (`../manual/`), written in parallel: that is the reference work, the one
you open with a precise question. This book is the other thing: it is read **from the first page to the
last**, each chapter builds on the previous ones, it keeps few numbers (only those that carry
an idea) and it explains the mechanisms with diagrams and comparisons.

Both are **derived** narratives. The findings, with their evidence, are in the documents of `../docs/`
and in the project's `../docs/en/decompilation.md`; the code of `../src/` and `../port/` is the final truth. **If this book
contradicts `docs/`, `docs/` is right**, and the book is never cited as evidence of anything.
When the documents say that something is "assumed" or "to be verified", the book says so too.

## How it is organized

**Part I** presents the game and the method: why the Mac version, how to read a PowerPC
executable, and how to prove that a function rewritten in C is the same as the original.

**Part II** opens the engine: what a tick does, how levels are loaded (and why this is
the biggest piece of work in the port), the small computer that runs the characters' scripts, and the world
they live in: hierarchy, sectors, collisions, cameras.

**Part III** deals with what comes out of the machine: the image as the game requested it from Direct3D 8,
the image as the port renders it with Vulkan, the sound, and the movies.

**Part IV** gathers the architecture of the port (one abstract interface per service, one backend per
platform) and what remains open.

Throughout the chapters, callouts like this one translate an idea into terms you may
already know:

> **Coming from Unity:** a callout of this kind relates an engine mechanism to the closest idea in
> Unity, OpenGL or Vulkan. The match is never exact, and the callout says where it stops.

## An example that comes back

One place comes back often: **Intro_15**, the first level where you really control Rayman. It has a
cutscene where Murfy, the little flying character who acts as a guide, explains the controls; platforms
surrounded by water that reflects the sky; a wooden door flanked by pillars; a tutorial that displays
"To jump, press the jump button.", without preventing Rayman from moving. It is also the level where the
native port stumbled most often, and almost every part of the engine has left a mark there: the camera, Murfy's
AI, the sound of the spoken lines, the water reflection, the data loader. When a chapter presents a
mechanism, it will often say where it can be seen in Intro_15.

## Conventions

Function and structure names are those of the code (`fn_vOneTrame`, `HIE_tdstSuperObject`): most of them
come from the Mac executable itself, which kept them (chapter 2). File paths are
relative to the root of the repository. The port's environment variables start with `R3_`. Dates are
those of the project's log, in December 2026.
