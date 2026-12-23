# The Rayman 3 engine, read and rebuilt — the book

*Translated from the [French original](../../README.md), which is the edition kept up to date first.*

A book for developers, about the engine of *Rayman 3* in its Mac 1.0.2 version (PowerPC), and about the
rayman3-source-port project, which decompiled it function by function and then ported it to native code. It is read **in
order**, from the first page to the last: each chapter builds on the previous ones, explains the mechanisms with diagrams
and comparisons (Unity, OpenGL, Vulkan), and keeps few numbers, only those that carry an idea.

| File | Contents |
|---|---|
| `book.md` | the book in a single Markdown file, chapters in order, table of contents at the top |
| `book.html` | the same book as one self-contained HTML page (style sheet included) |
| `chapters/*.md` | the source, one file per chapter, in page order |
| `figures/*.svg` | the diagrams; `../figures/make_figures.py` draws them |
| `../build.py` | assembles `book.md` and `book.html` |

## Its place beside the manual and the documentation

- The **manual** (`../../manual/en/`), written in parallel, is the reference work: you open it with a precise
  question. This book is the companion you read beforehand, from end to end.
- The **documentation** (`../../docs/`, and `../../docs/en/decompilation.md`) holds the findings and their evidence. The book is a
  narrative **derived** from it: in case of disagreement, **`docs/` is right**, and the book is **never**
  cited as evidence.
  When a document says that something is "assumed" or "to be verified", the book says so too.
- Unlike the manual, the book is a **draft** that is edited normally: when a finding changes in
  `docs/`, the chapter that tells it must change with it. Chapter 13 points out a few places where the sources
  do not agree yet.

## Building

```sh
python3 -I book/figures/make_figures.py --en   # the SVG diagrams, if a diagram has changed
python3 -I book/build.py --en                  # book.md + book.html
python3 -I book/build.py --en --mermaid        # same, the page loads Mermaid from a CDN
```

Python standard library only: `build.py` itself converts the subset of Markdown that the chapters use
(headings, paragraphs, bold, italics, code, links, images, code blocks, quotes, nested lists,
tables, rules, raw HTML lines). It prints the word count of each chapter.

`book.md` and `book.html` are **products** of the build: you edit the chapters, then rebuild.
Image paths in them are relative to the `book/en/` folder (`figures/…` for the diagrams, `../../docs/…` for the three
screenshots): open both files from that folder.

### The diagrams

- Most diagrams are in **ASCII**, in ```` ```text ```` blocks. They can be read anywhere: in an
  editor, on a code forge, in the HTML page, and in a PDF.
- Four diagrams are in **SVG**, drawn by `../figures/make_figures.py` (boxes, arrows and names from the project; no
  game content). Run this script again after changing it.
- ```` ```mermaid ```` blocks are accepted but not used today. `build.py` outputs them as
  `<pre class="mermaid">`: without an option, they stay readable as text; with `--mermaid`, the page loads the Mermaid
  script from a CDN and draws them (reading then requires network access). ASCII and SVG were preferred
  so that the book depends on no outside service.

### The PDF

`book.pdf` (A4, 72 pages as of 2026-12-12) is `book.html` printed by headless Chrome:

```sh
python3 -I book/build.py --en --pdf
```

`build.py` looks for Chrome or Chromium, opens it with a throwaway profile in a temporary folder (the user's
profile is never touched) and uses the print layout of the style sheet: margins, one
chapter per page, code blocks wrapped rather than cut off. Without Chrome, printing `book.html` from another
browser ("Save as PDF") gives the same result; with pandoc and a LaTeX engine:
`pandoc book.md -o book.pdf --pdf-engine=xelatex --toc -V lang=en -V geometry:margin=2cm`.

## What the book does not contain

No proprietary content: no code or assembly copied from the original executable, no game data, no new
image of the game. The only images are the three screenshots already tracked in `../../docs/`, taken in the
emulated original. The diagrams are drawn by the project. The function and structure names cited are those of the
reference code in `../../src/`.
