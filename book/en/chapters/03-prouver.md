# 3. Proving that a function is the same

## The problem

You have just written in C a function of sixty lines, from a disassembly of three hundred instructions.
It compiles. How do you know that it does **exactly** what the original did, on all inputs,
including the last bit of a real, including the way it writes to a global, including what it does
with a null pointer?

You cannot launch the game after each function. You need a way to execute **one** function of the original
and the same function in C, under the same conditions, and to compare. This is the **differential bench**, the
centerpiece of the project. This chapter describes its three forms, from the most mechanical to the closest to the
real game: the
bench on random inputs, the replay of snapshots taken in game, and the graft onto a real state. It ends with the
fourth form of verification, the least expected: the port itself.

## The random bench

![The differential bench.](figures/fig01-banc.svg)
<p class="legende">Figure 3.1 — The differential bench: the same input, two executions in the same emulated
processor, a bit-for-bit comparison.</p>

### Two versions in one processor

The main tool is called `tools/difftest2.py`. It compiles all of `src/` **for PowerPC**, with clang,
targeting the G4, and links the result at a fixed address. It then loads into **the same** Unicorn the original
fragment and this recompiled code. This Unicorn is not the standard one: it is rppc's, fixed to
behave like the 7447A (real conversions, floating-point status register, AltiVec). The two versions
therefore execute on the same processor, a few megabytes from each other.

For each function, the bench **draws cases**:

- a 4 KB test area, filled with values chosen to be interesting: pointers into the area
  itself, small integers, reals with their edge cases;
- the arguments, based on the decorated name (a pointer points into the area, a real goes into a floating-point register);
- the globals **that the function reads**, and only those, drawn at random as well.

It executes the original, resets everything (stack, test memory, and all the registers: the bench's history
shows that "forgotten" registers leaked from one draw to the next), executes the recompiled version, and compares
**bit for bit**: the test area, the globals, `r3` (over the width of the return type) and `f1`. By default, it repeats
until it gets fifty cases where the original executes without a fault during work, two hundred for the complete
suite.

> **Coming from Vulkan:** this is the spirit of a graphics API's conformance tests: you do not reread the
> driver's code, you give it inputs and compare the output with that of the reference, on so many cases that the
> probability of a hidden difference becomes low. The difference is that here the reference is a binary from 2004.

### Calling what does not exist yet

A function calls others. If one of them is not rewritten yet, the bench does not stop: any
call from the recompiled code to a missing function goes through a generated **stub**, which translates the
System V convention into the CFM convention (chapter 2) and calls the original. Both versions then execute **the same
called
code**. This is what made it possible to advance module by module, in any order, verifying each step.

Calls through a function pointer get the same treatment. The C remains ordinary C (`p_fn(…)`); at the
bench only, the indirect call is redirected to a small routine that jumps directly to a recompiled
function, or realigns the arguments for a transition vector of the original. And when the C takes the address
of a function to store it or compare it, the bench substitutes the original transition vector, so that
the pointers stored in memory are those of the game.

The system libraries (memory, strings, `rand`, mathematics) are served **identically** to both
versions by handlers written in Python, and the bench also compares the **call log**: a
function that calls `sprintf` with arguments other than the original's fails, even if its visible result is
the same. A string literal in the C is not at the address of the game's; it is compared by its text.

### What the bench tolerates, and what it cannot decide

A few differences are accepted, because they are not portable anyway: the payload and the sign
of a NaN when several operands are NaN; a read of page zero by the original alone, when CodeWarrior
moved a read ahead of the pointer test; an endless loop on both sides, on a linked list drawn
at random that closes on itself.

A case where **only the original faults** is declared undecidable: it was an invalid input for it, and
only the draws where it executes cleanly are counted. A fault of the recompiled code alone, on the other hand, remains a
failure. And a function for which **no** draw passes in the original is "not verified": nothing has
been compared, it needs a realistic state. This is the typical case of a function that follows three successive
pointers through engine structures: at random, you never land on a valid chain.

### A bench that has to be fast

The complete suite replays several thousand functions. Two ideas make it bearable. First, a
**fingerprint cache**: an original copy is replayed only if something has changed in what
concerns it (the normalized assembly of the recompiled function and of everything it calls, the addresses
used, the signature, the number of cases, the bench version). Then, **parallelism**: compilation is
done once, then the functions are spread over several processes, the longest first. A measurement
from December 8 gives the order of magnitude: on four modules, 385 cumulative seconds went down to 94, mostly
because the inputs are taken from a reserve of random words generated once, instead of being drawn
one by one in Python.

## Real states: capturing during a play session

The random bench has a structural weakness, which the project measured very early: **a condition inverted on
a rare value passes the bench**. If a branch is taken only when a byte is 7 or 8, or when a mouse
is plugged in, a few hundred draws will never see it. You need inputs that the game really
produces.

Hence the capture. A local addition to rppc replaces the first instruction of each targeted function with a
native **gateway**: when the game enters the function, the gateway takes a **snapshot** (all the
registers and all the readable memory pages), then executes the original instruction in a small trampoline and
hands control back. Outside the targeted calls, the game does not slow down. Pages are stored by content: an identical
page is written only once, from one snapshot to the next.

`tools/snaptest.py` then replays each snapshot: it reloads the memory at the same addresses, page by page
on first access (a function touches a few hundred of the some 73,000 pages), executes the original then the C,
and compares the final values of all the addresses written outside the stack, the native calls and the return
registers.

The first captures, on December 4, paid off right away: two real errors that the random bench
let through, two inverted conditions. The following ones found others: a material whose diffuse
color was written to the wrong fields, inverted hardware capability tests, a function ending
taken for dead code. When a difference remained obscure, a **write trace** (each write in a
given area, with the address of the instruction and the caller, in both executions) settled it.

### When capturing no longer pays

Captures are played by hand, in the emulated game: you arm the capture once in the desired level, you play,
you start again. The project wrote a methodical capture plan (`docs/en/plan_capture.md`): for each function
never captured, walk up the call graph to a trigger (an AI identifier used by a
level, a menu action, a type of effect) and deduce a game step from it. The honest assessment is in that same
document: the steps played yielded very little. Changing levels captured 2 functions out of 36 targeted, dying
from hits 0 out of 10. The "assumed" link between a player action and a function does not hold often
enough, because the action does not take the branch that calls the function. Captures stopped on
December 9.

## The graft: building the state you cannot play

The last form of bench combines the two previous ones. `tools/graft.py` calls **any** function,
the original then the C, on the memory of a snapshot taken in game, even if that function was not being
called at that moment. You set the arguments you want, you can prepare several cases, replace with
dummies the functions that would make a kernel call, and measure the **coverage**: the share of the original's
instructions actually executed.

This coverage measurement, added to the random bench as well, gave a clear list: 355 functions never
captured and poorly covered. Wave 10 verified them all by graft, most of them at 90–100% of the original.
For the functions that the game data never use, the state had to be **built**: AI
trees, a camera in shooting mode, links between characters, lights. This wave corrected twelve inverted
conditions that neither the random bench nor the captures had seen.

```text
  random bench          snapshot replay              graft onto real state
  (inputs drawn)        (the game called the         (we call the function
                         function, we replay it)       on a state taken in game)
  fast, exhaustive      realistic, but limited       realistic AND directed:
  on simple cases       to what the player           arguments set, coverage
                        managed to trigger           measured
```

## The original's bugs

A bench that compares bit for bit has an immediate consequence: **the C must reproduce the original's
errors**. Fixing a bug would change the behavior, and the bench would report it as a difference. The reference
code therefore keeps them, with a `sic` comment, and `docs/en/bugs_originaux.md` lists them so that a port
can decide knowingly whether to keep them or fix them behind an option.

The document counts dozens of them. A few examples set the tone:

- a memory copy in the camera which, for the last bytes, advances by **four** bytes each time instead
  of one;
- a color mask of the 16-bit R5G6B5 format where red spills into green;
- a reset of the animation stack sizes that writes zero only to the sizes that are **already** zero, and
  therefore has no effect;
- a table of 32 button masks read up to 63 entries;
- a save decoding into a 1,024-byte buffer that is never enlarged (the game's saves decode to
  510 bytes: the overflow does not happen in practice).

The project has learned not to file things too quickly. An independent audit of this document, on December 8, reread each
entry in the assembly: two entries were wrong, and a third was in fact an inverted condition
**of the C**, taken for a bug of the original. The same misunderstanding happened again later for two
functions of the collision and the AI. The lesson is simple: an "original bug" is a statement about
the assembly, and it is verified in the assembly, not in the C.

## The port as the last bench

One blind spot remained. The benches compare what a function writes to memory; some errors show
only when you play. The most telling case comes from Intro_15. In the native port, after the opening cutscene, the
camera stayed frozen sideways and a black triangle appeared at the bottom of the screen. The cause was an AI
condition, "is the character within the radius of this waypoint?", which returned the opposite of the original. The random
bench reached the comparison only once in 4,001 draws, and the snapshot replay does not compare the
stack, where the function writes its result. In the native build, the character that directs the cameras entered, from
the fourth
tick, a rule it never left again, and imposed its camera on every tick.

This is not an isolated case. By playing the port, nearly ten decompilation errors of this
kind were found: sound types 0 and 2 swapped (the camera stayed frozen on Murfy because the AI was waiting for the end
of a
spoken line that never finished), a successful field write taken for a fatal error, a mask test of a
display module badly translated (the water reflection lost the scenery). Each time, the correction was verified
**against the original**: a graft on real snapshots where the old C fails and the new one is identical. The
port finds the symptom; the original remains the judge.

## Two safeguards for what follows

The native port (part IV) had to modify `src/` for 64-bit: widen fields, replace hard-coded
sizes. How do you know that one of these touch-ups does not change the reference behavior? With
**`tools/native/asmdiff.py`**: after each porting pass, all of `src/` is recompiled for PowerPC and the
assembly is compared, function by function, with the previous one. A successful porting pass leaves the PowerPC assembly
**identical**. The project's log repeats it at each native fix: "PowerPC assembly unchanged".

The other safeguard, `tools/check64.py`, compiles `src/` for x86-64 and ARM64 and lists the
64-bit problems (conversions between pointers and integers, truncations); it also compiles for i386 to verify that
all the layout assertions hold. A new problem is a failure.

## Where things stand

As of this draft, the complete suite gives **2,929 original functions identical bit for bit**, and
3 failures, all explained:

- a function that reads uninitialized memory **in the original** (the result depends on what the bench
  drew);
- a function whose return register is left undefined by a square root from the library, and
  passed on as is by the caller;
- a limit of the bench: CodeWarrior passes a 16-byte vector by value in four registers, whereas the
  bench's clang build passes a pointer to a copy.

## What to remember

- The bench executes the original and the C in the same emulated processor, on the same inputs, and compares bit for bit.
- Functions not written yet are called in the original, which makes it possible to advance in any order.
- Random inputs let through conditions inverted on rare values; snapshots taken in
  game, then the graft onto real state, catch them.
- The original's bugs are reproduced and listed; a bug is proven in the assembly.
- The port finds symptoms the benches do not see; each correction is still verified against
  the original, and leaves the PowerPC assembly of the other functions unchanged.
