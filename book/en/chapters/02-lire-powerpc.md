# 2. Reading a PowerPC executable

## What we have in our hands

At the start, there is one file: the `Rayman 3` application, version 1.0.2, as launched on a 2004 Mac.
No source, no debug symbol file. This chapter tells what can be drawn from it, and
why it is far more than what the Windows version gives.

### A PEF container and "fragments"

Mac applications of that generation, when compiled for the Code Fragment Manager (CFM),
store their code in a **PEF** container. A container holds one or more *fragments*; the one that
interests us, the main fragment, carries the engine and Zonic's code. It has two useful sections:

- a **code section**, the PowerPC instructions;
- a **data section**, stored compressed ("pidata"), which contains the global variables, the tables
  of function pointers, the strings, and a list of **relocations** to apply at load time.

The `tools/pefreloc.py` tool decompresses the data section, applies the relocations, reads the imports (the
functions of the system libraries), the exports and the two entry points (main and initialization).
`tools/pefemu.py` loads the result into Unicorn and can execute an isolated function; a call to a
system library is replaced there by an instruction that returns zero. It is the seed of the benches of
chapter 3.

### PowerPC, just what you need

The G4 is a 32-bit **big-endian** processor: the first byte of a word in memory is its most significant
byte. It has thirty-two integer registers (`r0` to `r31`), thirty-two floating-point registers (`f0` to `f31`), and
a few special registers: the condition register `CR`, divided into four-bit fields; the counter
`CTR`, which also serves as the address for indirect calls; the floating-point status `FPSCR`. A function receives its
integer arguments in `r3`, `r4`… and its floating-point arguments in `f1`, `f2`…; it returns an integer in `r3`
and a real in `f1`. These two registers, `r3` and `f1`, are the ones the benches will compare on exit.

Under CFM, one register has an extra role: **`r2` points to the TOC** ("table of contents"), an area in the
middle of the data through which all globals pass. The code reads a global variable through an offset
from `r2`. In this project, the TOC lies 0x8000 bytes from the start of the data section, and some
variables are stored in the TOC area itself.

> **Coming from OpenGL:** the TOC plays the role of the global symbol table of a dynamically linked program (the
> GOT of ELF systems). What to remember is that a global has no fixed address in the code: it is
> found through an offset from a base register, and that register changes from one fragment to another.

CFM has one last peculiarity, which cost the project dearly: **a function pointer does not designate
code**. It designates a *transition vector*, two words that contain the address of the code and the value of `r2`
to load before calling it. All the function pointer tables of the engine (those of the AI in
particular, in chapter 6) are tables of transition vectors, and each indirect call goes through
`CTR`.

## The names: a gift from CodeWarrior

### Decorated names, with their types

The Windows executable has lost almost all its names. The Mac executable keeps about 6,700 of them, and these names are
**decorated** in the CodeWarrior manner, because part of the code is compiled as C++. An example:

```text
fn_p_stEvalTree__FP20HIE_tdstSuperObject_...
^^^^^^^^^^^^^^^  ^^^^^^^^^^^^^^^^^^^^^^^^^^^
function         F: a function; P: a pointer; 20: length of the type name that follows
name             (HIE_tdstSuperObject, 20 characters); then the next parameters
```

The name alone therefore says what the function receives. The C code reuses these signatures, and the bench uses them to
know in which registers to place which arguments.

### The engine's Hungarian notation

The engine follows a strict naming convention, called Hungarian, which says even more:

- the **module prefix**: `MTH_` for mathematics, `HIE_` for the hierarchy, `GLI_` for display,
  `SND_` for sound, and so on (some sixty modules, which chapter 4 sorts by role); the
  AI functions, for their part, often have no prefix;
- after `fn_`, **the return type**: `v` for nothing, `b` for a boolean, `l` for a long integer, `p_st` for a
  pointer to a structure, `x` for a real, `h` for a handle;
- the same convention for variables and fields: `uc`, `uw`, `ul` for unsigned integers of 8, 16
  and 32 bits, `a_` and `d_` for arrays, `g_` for a global.

`GAM_g_stEngineStructure`, for example, reads "GAM module, global, structure". It is a precious aid,
but not proof: the bench has met functions whose name lies. `INT_fn_xTrinomeResolution` carries an
"x" without returning a real, and `int2dB`, with no prefix, returns one. The bench therefore takes the return type
from the name, and, for "x", looks at what the original actually writes (`f1`, `r3` or nothing); when the
C definition contradicts it, the C wins.

### The traceback tables

CodeWarrior leaves, right after the code of each function, a small **traceback table**: a length on
16 bits, then the decorated name preceded by a dot. These tables served the debugging tools; here they serve
to split up the executable. The commercial disassembler used at the start (IDA) had merged 514 functions with
their neighbor and left empty or truncated names. `tools/tb_names.py` rebuilds the list from the traceback
tables: it goes from 6,240 to 6,754 functions.

## The structure templates

The Mac port had to solve a problem the PC did not have: some of the game data are written in
little-endian (the PC format), and the PowerPC reads them as big-endian. To swap them, it is not enough
to reverse the bytes of each 32-bit word: a structure mixes words, half-words, bytes and
strings. So Zonic described **each structure read from disk**, field by field, in "templates" that the
ZonicLib function `CByteSwap::ApplyTemplate` walks through.

These templates are built at startup by a C++ static initializer. `tools/templates.py` executes this
initializer in the emulator and decodes the result into `include/r3_templates.h`: 215 structures, 1,425 fields,
with their type, their arrays and their counters. It is a map of the engine's data that no other version
gives.

The project has learned to be a little wary of it. `docs/en/decompilation.md` says it in one sentence: **indicative only,
the code is
authoritative**. While recompiling, we found missing fields (an array is missing from the geometric object, and everything
that follows is shifted by 4 bytes), lists counted as a single pointer when they take three,
enumerations counted as zero bytes (which shifted every structure containing a transformation), and
wrong signs. The authoritative layout is that of the headers in `src/`, where each structure is defined
only once, in the module that owns it, with offset assertions (`R3_CHECK_OFFSET`) that fail at
compile time if a field is not in its place.

> **Coming from Unity:** the templates resemble what Unity's serializer does when it reads an asset
> file: a type description that guides the reading field by field. The difference is that here the
> description was found by chance, in a byte-swapping utility written for a port.

## What the compiler does behind your back

Reading CodeWarrior's assembly to turn it into equivalent C requires knowing its habits. `docs/en/decompilation.md`
gathers them into compilation rules, which apply to all the project's compilers.

**Fused operations.** The PowerPC can compute `a × c + b` in a single instruction (`fmadds`), with a
single rounding. CodeWarrior uses it often. A modern compiler might do so too, or not, depending on its
options; the result would then differ in the last bit. The project therefore forbids any implicit fusion
(`-ffp-contract=off`) and writes the original's fusions **explicitly**, with the macros `R3_FMA` and `R3_FMS`,
whose operands follow the order of the instruction. The result is the same bit for bit on PowerPC, ARM64 and
x86-64 with FMA.

**Single precision everywhere.** The engine's reals are `float`, and the calculation stays in single precision.

**Conversions from real to integer.** In C, converting a real outside the range of an integer is undefined, and
ARM64 and x86 do not do the same thing. The PowerPC saturates. All these conversions go through
`R3_FloatToS32`, which reproduces the saturation.

**Arithmetic modulo 2³².** CodeWarrior computes integers modulo 2³². A modern compiler considers a
signed overflow "undefined" and takes advantage of it: without an option, clang turned a `--n > 0` into `n > 1`.
Hence `-fwrapv`.

**No assumption about types.** CodeWarrior did not reorder memory accesses according to their types; clang
does (this is called type-based alias analysis, TBAA), and the decompiled code often rereads the same word under two
types. Hence `-fno-strict-aliasing`, and `-fno-delete-null-pointer-checks` so that null pointer tests do not
disappear.

**The compiler's little tricks.** CodeWarrior sometimes moves the read of a field ahead of the null pointer
test that protects it; the C does the test first. It calls two small routines to save and restore the
floating-point registers `f14` to `f31`; there is nothing to write in C for them.

**Byte order.** The C must never depend on byte order: it reads a field, never a byte
of a word.

## Two calling conventions

The original code follows the CFM calling convention, inherited from AIX. The C recompiled by clang follows that of
System V. They differ on a point that matters: under CFM, **a floating-point argument also reserves an integer
register**. A function that receives `(destination, échelle, source)` expects `source` in `r5` under CFM, and in
`r4` under System V. Structures passed by value are another trap: CodeWarrior can pass a
16-byte vector in four registers, where clang passes a pointer to a copy. The "stubs" of the benches
(chapter 3) take care of translating from one convention to the other, based on the decorated name of the function called.

## A reading method

With these tools, reading a function always follows the same path:

1. `tools/fundump.py` lists the functions of a module that remain to be written, with their calls and globals
   annotated, called functions first;
2. `tools/disas.py` gives the annotated disassembly of a function (`tools/ppcdis.py` goes through the LLVM
   disassembler, because capstone does not know some instructions such as `fcmpo`);
3. you write the C, with, before the function, a comment that starts with the **offsets of all its original
   copies** (the same function may appear at several addresses in the executable, with identical code),
   then a line that says what it does;
4. the bench compares it with each of its copies.

The readability rules are written in `docs/en/decompilation.md`: for equal exactness, C that a human can read without
the assembly alongside, explicit names (with "supposé", assumed, when the role is guessed), named constants,
structures rather than pointer arithmetic, and a short comment when a phrasing is there only
for fidelity.

## The trap that keeps coming back: the inverted condition

One reading error comes back so often in the project's history that it deserves to be named right away.
The PowerPC tests a condition in two steps: a comparison (or an instruction followed by a dot, such as
`clrlwi.`, which compares its result with zero) fills a field of `CR`, then a branch jumps according to one bit of that
field. `bf eq` reads "jump if the *equal* bit is **false**". Read backwards, it gives C that does exactly the
opposite of the original, and that compiles, and that runs.

The project's log counts dozens of them. Some had an effect only on rare values; others
broke the game spectacularly, but this was seen only by playing the port, much later: a successful
write of an AI field taken for a fatal failure (the game closed at the first ledge grab), a
condition "the character is within the radius of the waypoint" returned backwards (the Intro_15 camera stayed
frozen sideways). The next chapter explains why a bench, demanding as it is, let them through, and how
they were found.

## What to remember

- The Mac executable is a PEF container; globals go through the TOC (`r2`) and function pointers
  designate transition vectors.
- CodeWarrior's decorated names give the signatures; the traceback tables give the exact split.
- The byte-swap templates describe the structures, but only the code is authoritative.
- The C must neutralize what the modern compiler would do on its own: fusions, overflows, aliasing,
  conversions.
- The most frequent danger is not an obscure instruction, but a branch read backwards.
