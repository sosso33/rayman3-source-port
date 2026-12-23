#!/usr/bin/env python3
"""
difftest2.py — banc différentiel étendu : variables globales et appels vers des fonctions non recompilées.
Mêmes options que difftest.py (dont il réutilise la découverte, les entrées et la comparaison).

Globales : src/platform/r3_globals.tsv (nom, décalage dans la section de données, taille en octets) ; un
  décalage « code:0x… » désigne une constante de la section de code (chaîne…), liée mais jamais tirée au hasard.
  Le code recompilé les déclare `extern` ; elles sont liées à l'adresse de l'original (--defsym). Avant chaque
  cas, les globales lues par la fonction d'origine (entrées du TOC vers les données) et celles du registre sont
  tirées au hasard ; après, elles sont comparées avec la zone de test.
Appels : tout symbole non défini du code recompilé qui n'est ni une globale ni une fonction de plate-forme
  est une fonction d'origine (nom avant « __F », première copie de build/functions.tsv). Un raccord est
  généré : ABI SysV (clang) -> ABI CFM (registre entier réservé par chaque flottant, TOC dans r2, zone de
  liaison de 24 octets + 32 octets de paramètres), puis appel de l'original. Huit mots d'arguments au plus.

EN: difftest2.py — extended differential test bench: global variables and calls to functions not rewritten.
Same options as difftest.py (whose discovery, inputs and comparison it reuses).

Globals: src/platform/r3_globals.tsv (name, offset in the data section, size in bytes); a "code:0x…"
  offset designates a constant of the code section (string…), linked but never drawn at random.
  The rewritten code declares them `extern`; they are linked to the original's address (--defsym). Before
  each case, the globals read by the original function (TOC entries to the data) and those of the
  registry are drawn at random; afterwards, they are compared along with the test area.
Calls: any undefined symbol of the rewritten code that is neither a global nor a platform function is an
  original function (name before "__F", first copy of build/functions.tsv). A hookup is generated: SysV
  ABI (clang) -> CFM ABI (integer register reserved by each float, TOC in r2, 24-byte linkage area + 32
  bytes of parameters), then call of the original. Eight argument words at most.
"""
import os as _os
_G4 = _os.path.join(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))), "build/unicorn-g4")
if _os.path.exists(_os.path.join(_G4, "libunicorn.2.dylib")):
    _os.environ.setdefault("LIBUNICORN_PATH", _G4)   # Unicorn fidèle au G4 (tools/build_unicorn_g4.sh) | EN: Unicorn faithful to the G4 (tools/build_unicorn_g4.sh)
import bisect
from unicorn import UC_HOOK_BLOCK  # noqa: E402
import os
import random
import resource
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import difftest as dt  # noqa: E402
import pefemu  # noqa: E402
from pefemu import EXTRA, SCRATCH  # noqa: E402

DATA = pefemu.DATA
import platform_handlers  # noqa: E402
import icall  # noqa: E402
import imports  # noqa: E402

PLATFORM = {"R3_MemMove": pefemu.R3_MEMMOVE, **platform_handlers.HANDLERS}
MEMORY_LIMIT = 2 << 30         # octets (ru_maxrss est en octets sous macOS) | EN: bytes (ru_maxrss is in bytes under macOS)
IMPORT_LOG_MAX = 20000
LOOP_PROBE = 50                # tirages : si l'original atteint la limite sur tous, la fonction est abandonnée | EN: draws: if the original hits the limit on all of them, the function is abandoned
FUNCTION_BUDGET = 120          # secondes par copie, au plus (cas déjà obtenus gardés)         # entrées du journal des appels de bibliothèque par exécution, au plus | EN: seconds per copy, at most (cases already obtained kept) # entries of the library call log per execution, at most
GLOBAL_WINDOW = 64            # octets tirés au hasard autour d'une globale de taille inconnue | EN: bytes drawn at random around a global of unknown size


def load_globals():
    """Registres de globales : src/platform/r3_globals.tsv et src/<module>/globals.tsv (même format).
    Un même nom à deux adresses différentes est une erreur ; deux noms pour une adresse sont permis (alias).

    EN: Global registries: src/platform/r3_globals.tsv and src/<module>/globals.tsv (same format).
    One same name at two different addresses is an error; two names for one address are allowed (alias)."""
    import glob as _glob
    g = {}
    files = [os.path.join(dt.ROOT, "src/platform/r3_globals.tsv")] + sorted(
        _glob.glob(os.path.join(dt.ROOT, "src/*/globals.tsv")))
    for path in files:
        if not os.path.exists(path):
            continue
        for line in open(path):
            line = line.split("#")[0].strip()
            if not line:
                continue
            name, off, size = line.split("\t")[:3]
            kind = "data"
            if off.startswith("code:"):
                kind, off = "code", off[5:]
            v = (int(off, 0), int(size, 0), kind)
            if name in g and g[name] != v:
                raise SystemExit(f"globale {name} définie deux fois avec des adresses différentes ({path})")
            g[name] = v
    return g


def undefined_symbols(objs):
    """Symboles non définis de l'ensemble des objets (un symbole défini par un autre objet n'en fait pas partie).
    EN: Undefined symbols of the set of objects (a symbol defined by another object is not part of it)."""
    undef, defined = set(), set()
    for o in objs:
        r = subprocess.run([f"{dt.LLVM}/llvm-nm", "--undefined-only", o], capture_output=True, text=True)
        undef |= {l.split()[-1] for l in r.stdout.splitlines() if l.strip()}
        r = subprocess.run([f"{dt.LLVM}/llvm-nm", "--defined-only", o], capture_output=True, text=True)
        defined |= {l.split()[-1] for l in r.stdout.splitlines() if l.strip()}
    return undef - defined


def thunk_asm(name, target, toc, kinds):
    """Raccord SysV -> CFM pour une fonction d'origine de paramètres `kinds` (cf. difftest.arg_kinds).
    Arguments entiers : SysV r3…r10 puis pile de l'appelant (8 + 4j) ; CFM : mot k dans r(3+k) si k < 8, sinon
    dans la zone de paramètres (24 + 4k) du cadre du raccord. Un flottant réserve un mot (deux pour un double)
    sous CFM. Les flottants restent dans f1…f8 ; au-delà, SysV les met dans la zone de débordement (partagée avec
    les entiers) et le raccord les charge dans f9…f13.

    EN: SysV -> CFM hookup for an original function with parameters `kinds` (cf. difftest.arg_kinds).
    Integer arguments: SysV r3…r10 then the caller's stack (8 + 4j); CFM: word k in r(3+k) if k < 8,
    otherwise in the parameter area (24 + 4k) of the hookup's frame. A float reserves one word (two for a
    double) under CFM. Floats stay in f1…f8; beyond, SysV puts them in the overflow area (shared with the
    integers) and the hookup loads them into f9…f13."""
    FRAME = 256
    moves, stack_in, gs, gc = [], [], 0, 0      # gs : rang entier SysV ; gc : mot CFM | EN: gs: SysV integer rank; gc: CFM word
    fs, over, fl_loads = 0, 8, []               # fs : rang flottant ; over : curseur de la zone de débordement SysV | EN: fs: float rank; over: cursor of the SysV overflow area
    for k in kinds:
        if k[0] == "f":
            dbl = k[1]
            if fs >= 8:
                # au-delà de f8, SysV passe le flottant dans la zone de débordement de l'appelant (float : 4 octets,
                # double : 8 octets alignés sur 8), partagée avec les entiers au-delà de r10 ; CFM l'attend dans f9…f13
                # EN: beyond f8, SysV passes the float in the caller's overflow area (float: 4 bytes, double: 8 bytes
                # aligned
                # on 8), shared with the integers beyond r10; CFM expects it in f9…f13
                if dbl:
                    over = (over + 7) & ~7
                if fs >= 13:
                    raise ValueError(f"{name} : plus de 13 arguments flottants")
                fl_loads.append((fs + 1, over, dbl))
                over += 8 if dbl else 4
            fs += 1
            gc += 2 if dbl else 1                    # CFM : un flottant réserve ses mots dans les registres entiers | EN: CFM: a float reserves its words in the integer registers
            continue
        if gs >= 8:
            src = ("s", over)
            over += 4
        else:
            src = ("r", 3 + gs)
        dst = ("r", 3 + gc) if gc < 8 else ("s", 24 + 4 * gc)
        if 24 + 4 * gc >= FRAME - 16:
            raise ValueError(f"{name} : trop d'arguments")
        if src != dst:
            (moves if dst[0] == "r" else stack_in).append((src, dst))
        gs += 1
        gc += 1
    lines = [f".globl {name}", f"{name}:", f"  stwu 1, -{FRAME}(1)", "  mflr 0", f"  stw 0, {FRAME + 4}(1)",
             f"  stw 2, {FRAME - 12}(1)"]
    # d'abord les arguments qui vont sur la pile (leur source peut être un registre qu'on va écraser)
    # EN: first the arguments that go on the stack (their source may be a register that is about to be overwritten)
    for src, dst in stack_in:
        if src[0] == "r":
            lines.append(f"  stw {src[1]}, {dst[1]}(1)")
        else:
            lines += [f"  lwz 0, {FRAME + src[1]}(1)", f"  stw 0, {dst[1]}(1)"]
    for src, dst in sorted(moves, key=lambda m: -m[1][1]):   # du dernier au premier : pas d'écrasement | EN: from last to first: no overwriting
        if src[0] == "r":
            lines.append(f"  mr {dst[1]}, {src[1]}")
        else:
            lines.append(f"  lwz {dst[1]}, {FRAME + src[1]}(1)")
    for fr, off, dbl in fl_loads:
        lines.append(f"  {'lfd' if dbl else 'lfs'} {fr}, {FRAME + off}(1)")
    lines += [f"  lis 2, {toc >> 16:#x}", f"  ori 2, 2, {toc & 0xFFFF:#x}",
              f"  lis 12, {target >> 16:#x}", f"  ori 12, 12, {target & 0xFFFF:#x}",
              "  mtctr 12", "  bctrl", f"  lwz 2, {FRAME - 12}(1)", f"  lwz 0, {FRAME + 4}(1)", "  mtlr 0",
              f"  addi 1, 1, {FRAME}", "  blr"]
    return "\n".join(lines) + "\n"


def log_imports(emu):
    """Chaque appel d'un import sans effet visible au banc (sans gestionnaire : li r3,0 ; blr, ou gestionnaire
    vide) est noté dans emu.import_log avec ses arguments connus (imports.ARGS) : sans cela, un appel oublié ou en
    trop passerait inaperçu. Les autres (memset, strcpy, sqrt…) ont un effet en mémoire ou un résultat déjà
    comparés.

    EN: Each call to an import with no visible effect on the test bench (no handler: li r3,0 ; blr, or empty
    handler) is noted in emu.import_log with its known arguments (imports.ARGS): without that, a forgotten or
    extra call would go unnoticed. The others (memset, strcpy, sqrt…) have an effect in memory or a result
    already compared."""
    emu.import_log = []
    for name, code in emu.import_code.items():
        h = emu.handlers.get(code)
        if h is not None and h is not platform_handlers._nop:
            continue

        def logged(e, name=name, h=h):
            a = imports.ARGS.get(name)
            if isinstance(a, int):
                args = tuple(e.reg(dt.GPR[i]) for i in range(a))
            elif isinstance(a, str):
                args = tuple(e.mu.reg_read(dt.FPR[i]) for i in range(int(a[1:])))
            else:
                args = ()
            if len(e.import_log) < IMPORT_LOG_MAX:
                e.import_log.append((name, tuple(_logged_arg(e, x) for x in args)))
            else:
                # boucle qui appelle sans fin : au-delà, seul le nombre d'appels est compté (mémoire bornée)
                # EN: loop that calls endlessly: beyond, only the number of calls is counted (bounded memory)
                if not isinstance(e.import_log[-1], int):
                    e.import_log.append(0)
                e.import_log[-1] += 1
            if h:
                h(e)
            else:
                e.set_reg(dt.GPR[0], 0)     # comme le « li r3,0 » du code d'import, que pefemu saute après un gestionnaire | EN: like the "li r3,0" of the import code, which pefemu skips after a handler
        emu.handlers[code] = logged


def _logged_arg(e, x):
    """Argument d'un appel journalisé. Adresse de pile : « PILE » (cadres de tailles différentes). Adresse d'une
    constante (section de code de l'original ou image recompilée, en lecture seule) : son texte jusqu'au zéro, car
    une chaîne littérale du C n'est pas à l'adresse de celle du jeu (format de sprintf, message de débogage…).

    EN: Argument of a logged call. Stack address: "PILE" (frames of different sizes). Address of a constant
    (original's code section or rewritten image, read-only): its text up to the zero, since a C string
    literal is not at the address of the game's one (sprintf format, debug message…)."""
    if not isinstance(x, int):
        return x
    if dt.is_stack_addr(x):
        return "PILE"
    for base, size in ((pefemu.CODE, len(e.pef.code)), (EXTRA, len(getattr(e, "recomp_image", b"")))):
        if base <= x < base + size:
            b = e.read(x, min(512, base + size - x))
            return ("CHAÎNE", b.split(b"\0")[0])
    return x


def new_tv(emu, code):
    """Vecteur de transition créé pour le banc (fonction dont l'original n'a pas de vecteur).
    EN: Transition vector created for the test bench (function whose original has no vector)."""
    from unicorn import UC_PROT_READ, UC_PROT_EXEC
    a = emu.new_stub(lambda e: None)
    emu.mu.mem_protect(pefemu.STUB, 0x100000, UC_PROT_READ | UC_PROT_EXEC | 2)
    emu.mu.mem_write(a, struct.pack(">II", code, emu.toc))
    emu.mu.mem_protect(pefemu.STUB, 0x100000, UC_PROT_READ | UC_PROT_EXEC)
    return a


def build(emu, idx_by_base):
    os.makedirs(dt.BUILD, exist_ok=True)
    globs = load_globals()
    # pointeurs de fonction : voir icall.py
    # EN: function pointers: see icall.py
    asms = icall.compile_sources(dt)
    objs = icall.assemble(dt, asms, set(idx_by_base) - set(globs))
    emu.asms = asms
    defsyms = {}
    for k, h in PLATFORM.items():
        if not any(n in emu.import_code for n in imports.import_names(k)):
            defsyms[k] = emu.new_stub(h)
    idx = {off: mangled for off, mangled in idx_by_base.values()}
    emu.icalls = icall.IndirectCalls(
        lambda code: dt.arg_kinds(idx[code - pefemu.CODE]) if code - pefemu.CODE in idx else None,
        lambda a: EXTRA <= a < EXTRA + pefemu.EXTRA_SIZE)
    emu.icalls.install(emu)
    tvs = icall.original_tvs(emu.pef)
    thunks, called = [icall.IndirectCalls.STUB_ASM], {}
    for sym in sorted(undefined_symbols(objs)):
        if sym == "__r3_icall":
            continue
        imp = next((n for n in imports.import_names(sym) if n in emu.import_code), None)
        if imp is not None:
            # import du fragment : même code que l'original (gestionnaire Python s'il en a un), appel journalisé
            # EN: fragment import: same code as the original (Python handler if it has one), call logged
            defsyms[sym] = emu.import_code[imp]
            continue
        if sym in PLATFORM:
            continue
        if sym.startswith("__tv_"):
            off = idx_by_base[sym[5:]][0]
            defsyms[sym] = DATA + tvs[off] if off in tvs else new_tv(emu, pefemu.CODE + off)
            continue
        if sym in globs:
            off, _size, kind = globs[sym]
            defsyms[sym] = (pefemu.CODE if kind == "code" else DATA) + off
            continue
        if sym not in idx_by_base:
            raise SystemExit(f"symbole inconnu : {sym} (ni globale du registre, ni fonction d'origine)")
        off, mangled = idx_by_base[sym]
        kinds = dt.arg_kinds(mangled)
        if kinds is None and "__F" not in mangled:
            kinds = dt.c_param_kinds(sym)       # nom non décoré (« extern "C" ») : types du prototype C | EN: undecorated name ("extern "C""): types from the C prototype
        try:
            if kinds is None:
                raise ValueError(f"signature non gérée ({mangled})")
            thunks.append(thunk_asm(sym, pefemu.CODE + off, emu.toc, kinds))
            called[sym] = off
        except ValueError as e:
            # raccord impossible : l'appel s'arrête sur « trap » (faute du seul code recompilé, visible au banc)
            # EN: hookup impossible: the call stops on "trap" (fault of the rewritten code alone, visible on the bench)
            print(f"RACCORD IMPOSSIBLE vers {sym} : {e}")
            thunks.append(f".globl {sym}\n{sym}:\n  trap\n")
    if thunks:
        s = os.path.join(dt.BUILD, "thunks.s")
        open(s, "w").write("  .text\n" + "".join(thunks))
        o = s + ".o"
        subprocess.run([f"{dt.LLVM}/clang", "--target=powerpc-unknown-linux-gnu", "-c", s, "-o", o], check=True)
        objs.append(o)
    lds = os.path.join(dt.BUILD, "link.ld")
    with open(lds, "w") as f:
        f.write(f"SECTIONS {{ . = {EXTRA:#x}; .text : {{ *(.text*) }} .rodata : {{ *(.rodata*) *(.sdata2*) }}"
                f" .data : {{ *(.data*) *(.sdata*) *(.bss*) *(.sbss*) *(COMMON) }} /DISCARD/ : {{ *(.comment)"
                f" *(.note*) *(.eh_frame*) }} }}\n")
    elf = os.path.join(dt.BUILD, "recomp.elf")
    subprocess.run(["ld.lld", "-static", "-e", "0", "-T", lds, *[f"--defsym={k}={v:#x}" for k, v in defsyms.items()],
                    *objs, "-o", elf], check=True)
    binf = os.path.join(dt.BUILD, "recomp.bin")
    subprocess.run([f"{dt.LLVM}/llvm-objcopy", "-O", "binary", elf, binf], check=True)
    emu.recomp_image = open(binf, "rb").read()
    emu.write(EXTRA, emu.recomp_image)
    # code recompilé en lecture seule (il n'a pas de données propres : les globales sont celles de l'original)
    # EN: rewritten code read-only (it has no data of its own: the globals are those of the original)
    from unicorn import UC_PROT_READ, UC_PROT_EXEC
    emu.mu.mem_protect(EXTRA, pefemu.EXTRA_SIZE, UC_PROT_READ | UC_PROT_EXEC)
    nm = subprocess.run([f"{dt.LLVM}/llvm-nm", "--defined-only", elf], capture_output=True, text=True, check=True)
    syms = {l.split()[2]: int(l.split()[0], 16) for l in nm.stdout.splitlines()}
    emu.icalls.hook(emu, syms["__r3_icall"])
    return syms, globs, called


def function_globals(emu, off, size):
    """Décalages (section de données) des globales lues par le TOC dans la fonction d'origine.
    EN: Offsets (data section) of the globals read through the TOC in the original function."""
    import re
    lst = dt_listing(emu)
    out = set()
    for a in range(off, off + size, 4):
        ins = lst.get(a)
        if not ins:
            continue
        m = re.search(r"(-?0x[0-9a-f]+|-?\d+)\(r2\)", ins[1])
        if m:
            slot = 0x8000 + int(m.group(1), 0)
            r = emu.pef.relocs.get(slot)
            if r and r[0] == "data":
                # table de sauts d'un switch, ou table de pointeurs de code : constante du programme, pas tirée
                # au hasard (l'original sauterait n'importe où)
                # EN: jump table of a switch, or table of code pointers: program constant, not drawn at random (the
                # original
                # would jump anywhere)
                if emu.pef.relocs.get(r[1], ("",))[0] != "code":
                    out.add(r[1])
            elif r is None and ins[0].startswith(("lwz", "lhz", "lha", "lbz", "lfs", "stw", "sth", "stb", "stfs")):
                out.add(slot)            # variable rangée dans la zone du TOC elle-même (pas de relocation) | EN: variable stored in the TOC area itself (no relocation)
    return out


_LST = None


def dt_listing(emu):
    global _LST
    if _LST is None:
        import ppcdis
        _LST = ppcdis.code_listing(emu.pef, os.path.join(dt.ROOT, "build/code.dis.pkl"))
    return _LST


_DIRTY = set()


def track_writes(emu):
    """Pages de la section de données écrites depuis la dernière restauration (crochet d'écriture).
    EN: Pages of the data section written since the last restore (write hook)."""
    from unicorn import UC_HOOK_MEM_WRITE

    def hook(mu, access, addr, size, value, user):
        _DIRTY.add((addr - DATA) >> 12)
        if ((addr + size - 1 - DATA) >> 12) != ((addr - DATA) >> 12):
            _DIRTY.add((addr + size - 1 - DATA) >> 12)
    emu.mu.hook_add(UC_HOOK_MEM_WRITE, hook, begin=DATA, end=DATA + len(emu.pef.data) - 1)
    # écritures faites par les gestionnaires Python (memmove, memset…) : elles ne passent pas par le crochet
    # EN: writes made by the Python handlers (memmove, memset…): they do not go through the hook
    raw_write = emu.write

    def write(addr, b):
        if DATA <= addr < DATA + len(emu.pef.data) and b:
            for pg in range((addr - DATA) >> 12, ((addr + len(b) - 1 - DATA) >> 12) + 1):
                _DIRTY.add(pg)
        raw_write(addr, b)
    emu.write = write


def restore_dirty(emu, pristine):
    """Remet la section de données dans son état d'origine, page modifiée par page modifiée.
    EN: Puts the data section back in its original state, modified page by modified page."""
    for pg in list(_DIRTY):
        a = pg << 12
        emu.mu.mem_write(DATA + a, pristine[a:a + 4096])
    _DIRTY.clear()


_CTX = {}


def keep_code_words(g, b, c):
    """Dans une zone tirée au hasard, rétablit les mots relogés vers le code (tables de sauts des switch, pointeurs
    de fonction, tables de méthodes) : ce sont des constantes du programme. Tirés au hasard, ils font sauter
    l'original n'importe où et les cas du switch ne sont jamais comparés (les fenêtres de 64 octets autour des
    globales voisines recouvrent souvent une table).

    EN: In an area drawn at random, restores the words relocated to the code (switch jump tables, function
    pointers, method tables): they are program constants. Drawn at random, they make the original jump
    anywhere and the switch cases are never compared (the 64-byte windows around neighboring globals often
    overlap a table)."""
    words = c["code_words"]
    lo, hi = g, g + len(b)
    i = bisect.bisect_left(words, lo)
    if i == len(words) or words[i] >= hi:
        return b
    b = bytearray(b)
    pristine = c["pristine"]
    while i < len(words) and words[i] < hi:
        w = words[i]
        n = min(4, hi - w)
        b[w - lo:w - lo + n] = pristine[w:w + n]
        i += 1
    return bytes(b)


def function_instructions(emu, off, size):
    """Instructions de la fonction d'origine : jusqu'à la table de traçage (premier mot nul) ou à la fin.
    EN: Instructions of the original function: up to the traceback table (first null word) or to the end."""
    words = emu.read(pefemu.CODE + off, size) if size else b""
    for i in range(0, len(words) - 3, 4):
        if words[i:i + 4] == b"\0\0\0\0":
            return max(1, i // 4)
    return max(1, len(words) // 4)


def test_one(job):
    """Teste une copie d'origine (off) de la fonction recompilée cname. -> (décalage, résultat, ligne à afficher)
    EN: Tests one original copy (off) of the rewritten function cname. -> (offset, result, line to print)"""
    import time
    c = _CTX
    emu, o, syms, regions_of = c["emu"], c["o"], c["syms"], c["regions_of"]
    fname, cname, off, mangled, kinds, ret = job
    t0 = time.time()
    # repère de la fonction en cours (BUILD/en_cours/<pid>) : on voit ce qui tourne longtemps
    # EN: marker of the current function (BUILD/en_cours/<pid>): one can see what runs for a long time
    mark = os.path.join(dt.BUILD, "en_cours", str(os.getpid()))
    os.makedirs(os.path.dirname(mark), exist_ok=True)
    open(mark, "w").write(f"{cname} @ {off:#x} depuis {time.strftime('%H:%M:%S')}\n")
    try:
        return _test_one(c, emu, o, syms, regions_of, fname, cname, off, mangled, kinds, ret, t0)
    finally:
        try:
            os.remove(mark)
        except OSError:
            pass


def _test_one(c, emu, o, syms, regions_of, fname, cname, off, mangled, kinds, ret, t0):
    import time
    dt.off_hint[0] = off
    regions = regions_of(off)
    rng = random.Random(f"{o.seed}:{off}")
    fails, nans, faults, orig_faults, first = 0, 0, 0, 0, None
    limits, t_limit = 0, 0.0          # exécutions arrêtées par la limite d'instructions, et leur durée | EN: executions stopped by the instruction limit, and their duration
    useful, k = 0, -1
    # on tire jusqu'à n cas où l'original s'exécute sans faute (au plus 20 n tirages) : les fonctions
    # qui suivent plusieurs pointeurs aléatoires tombent sinon presque toujours sur une faute
    # EN: draw until there are up to n cases where the original runs without a fault (at most 20 n draws):
    # functions that follow several random pointers otherwise almost always hit a fault
    mem_error = False
    stop = None
    # --cov : instructions de l'original exécutées sur les tirages menés à terme sans faute (couverture)
    # EN: --cov: instructions of the original executed over the draws completed without a fault (coverage)
    cov_all, cov_run, cov_hook = set(), set(), None
    if o.cov:
        n_instr = function_instructions(emu, off, c["sizes"].get(off, 0))

        def on_block(mu, addr, size, user):
            cov_run.update(range(addr, addr + size, 4))
        lo = pefemu.CODE + off
        cov_hook = emu.mu.hook_add(UC_HOOK_BLOCK, on_block, begin=lo, end=lo + 4 * n_instr - 1)
    while useful < o.n and k < 20 * o.n:
        k += 1
        if k == LOOP_PROBE and useful == 0 and limits >= LOOP_PROBE:
            stop = "boucle"                   # l'original boucle sur tous les premiers tirages : inutile d'insister | EN: the original loops on all the first draws: no point insisting
            break
        if time.time() - t0 > FUNCTION_BUDGET:
            stop = "budget"
            break
        if k % 16 == 0 and resource.getrusage(resource.RUSAGE_SELF).ru_maxrss > MEMORY_LIMIT:
            mem_error = True                  # garde-fou : un cas imprévu ne doit pas remplir la mémoire d'échange | EN: safeguard: an unforeseen case must not fill the swap space
            break
        zone, vals = dt.make_case(rng, kinds)
        gvals = [(g, keep_code_words(g, dt.rand_bytes(rng, sz), c)) for g, sz in regions]
        outs = []
        for addr, cfm in ((pefemu.CODE + off, True), (syms[cname], False)):
            t1 = time.time()
            restore_dirty(emu, c["pristine"])
            platform_handlers.reset()
            for g, b in gvals:
                emu.write(DATA + g, b)
            emu.import_log = []
            cov_run.clear()
            r = dt.run_one(emu, addr, vals, zone, cfm)
            if cfm and r[3] is None:
                cov_all |= cov_run
            gl = b"".join(emu.read(DATA + g, sz) for g, sz in regions)
            outs.append((r[0] + gl, r[1], r[2], r[3], list(emu.import_log)))
            if r[3] is not None and "limite" in r[3]:
                limits += 1
                t_limit += time.time() - t1
            if cfm and r[3] is not None:
                break           # faute ou limite dans l'original : tirage indécidable, la recompilée n'est pas jouée | EN: fault or limit in the original: undecidable draw, the rewritten one is not run
        if len(outs) == 1:
            faults += 1
            if "limite" not in outs[0][3]:
                orig_faults += 1
            continue
        useful += 1
        st, d = dt.compare(outs[0], outs[1], ret)
        if st == "diff":
            fails += 1
            first = first or (k, d, vals)
        elif st == "nan":
            nans += 1
        elif d:
            faults += 1
    if cov_hook is not None:
        emu.mu.hook_del(cov_hook)
    tag = f"{cname} @ {off:#x}"
    if mem_error:
        line = f"ERREUR {tag} : plus de {MEMORY_LIMIT >> 30} Go de mémoire au cas {k} (test abandonné)"
        return off, dict(name=cname, ok=False, unverified=False, cases=useful, drawn=k, fails=0, error="mémoire",
                         secs=round(time.time() - t0, 2)), line
    if fails:
        k1, d, vals = first
        line = f"ÉCHEC {tag} : {fails}/{o.n} ; cas {k1} {vals} : {d}"
    elif useful == 0:
        # aucun cas où l'original s'exécute sans faute : rien n'a été comparé
        # EN: no case where the original runs without a fault: nothing was compared
        why = {"boucle": f"l'original boucle sur les {LOOP_PROBE} premiers tirages",
               "budget": f"budget de {FUNCTION_BUDGET} s épuisé"}.get(stop, "état global à fournir")
        line = f"NON VÉRIFIÉE {tag} : aucun cas sans faute sur {k + 1} tirés ({why})"
    else:
        line = f"OK    {tag} ({useful} cas sans faute sur {k + 1} tirés, {len(regions)} globales" + (
            f" ; budget de {FUNCTION_BUDGET} s épuisé)" if stop == "budget" else ")")
    res = dict(name=cname, ok=not fails and useful > 0, unverified=useful == 0 and not fails, cases=useful,
               drawn=k + 1, fails=fails, nan_only=nans, faults=faults, orig_faults=orig_faults,
               limits=limits, secs_limits=round(t_limit, 2), secs=round(time.time() - t0, 2),
               n=o.n, stop=stop)
    if o.cov:
        res["cov"] = round(len(cov_all) / max(1, n_instr), 3)    # budget ou boucle : ne pas rejouer à chaque passage pour la même raison | EN: budget or loop: do not replay on every run for the same reason
    return off, res, line


def main():
    import argparse, bisect
    import json
    import multiprocessing
    import time
    import benchcache
    ap = argparse.ArgumentParser()
    ap.add_argument("-n", type=int, default=50,
                    help="cas sans faute par copie (défaut 50 pendant le travail ; la suite complète en fait 200)")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("-v", action="store_true")
    ap.add_argument("--src")
    ap.add_argument("--build")
    ap.add_argument("--json")
    ap.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 2) - 1),
                    help="processus de test en parallèle (défaut : nombre de cœurs - 1)")
    ap.add_argument("--no-cache", action="store_true",
                    help="rejouer toutes les fonctions (sinon : seulement celles dont l'empreinte a changé)")
    ap.add_argument("--cov", action="store_true",
                    help="mesure la part des instructions de l'original exécutées (résultats sans mesure rejoués)")
    ap.add_argument("motifs", nargs="*")
    o = ap.parse_args()
    t_start = time.time()
    if o.src:
        dt.SRC_DIRS = o.src.split(",")
    if o.build:
        dt.BUILD = os.path.abspath(o.build)
    emu = pefemu.PefEmu(dt.FRAGMENT)
    emu.mu.reg_write(dt.UC_PPC_REG_MSR, emu.mu.reg_read(dt.UC_PPC_REG_MSR) | 0x2000 | 0x02000000)
    emu.on_import("BlockMoveData", pefemu.BLOCKMOVEDATA)
    for name, h in platform_handlers.HANDLERS.items():
        if name in emu.import_code:
            emu.on_import(name, h)
    log_imports(emu)
    idx = dt.load_index()
    sizes = {int(l.split("\t")[0], 16): int(l.split("\t")[1]) for l in open(os.path.join(dt.ROOT, "build/functions.tsv"))}
    by_base = {}
    for off in sorted(idx):
        b = dt.base_name(idx[off])
        if not b.endswith(tuple(f"_{i}" for i in range(10))) or b not in by_base:
            by_base.setdefault(b, (off, idx[off]))
    syms, globs, called = build(emu, by_base)
    sizes_by_off = {g: sz for g, sz, kind in globs.values() if kind == "data"}

    def regions_of(off):
        # globales tirées au hasard : celles que lit la fonction d'origine (taille du registre si connue)
        # EN: globals drawn at random: those read by the original function (registry size if known)
        return sorted({(g, max(GLOBAL_WINDOW, sizes_by_off.get(g, 0)) if sizes_by_off.get(g, 0) <= 4096
                        else GLOBAL_WINDOW) for g in function_globals(emu, off, sizes[off])})

    def external(name):
        n = name[5:] if name.startswith("__tv_") else name
        if name in globs:
            return ("g",) + tuple(globs[name])
        if n in by_base:
            return ("f", by_base[n][0])
        return None
    fp = benchcache.Fingerprints(emu.asms, external)
    version = benchcache.bench_version()
    cache = benchcache.Cache(not o.no_cache)

    jobs, keys, cached = [], {}, []
    for fname, cname, offs in dt.discover():
        if o.motifs and not any(m in cname for m in o.motifs):
            continue
        if cname not in syms:
            print(f"ABSENT {cname}")
            continue
        asm = os.path.join(dt.BUILD, os.path.relpath(fname, dt.ROOT).replace("/", "_") + ".s")
        for off in offs:
            mangled = idx.get(off)
            kinds = dt.arg_kinds(mangled) if mangled else None
            if kinds is None:
                print(f"SAUTÉ {cname} @ {off:#x}")
                continue
            fpk = fp.closure(asm, cname)
            if fpk is None:
                print(f"SAUTÉ {cname} @ {off:#x} : absente de la construction PowerPC (native seulement ?)")
                continue
            ret = dt.result_kind(mangled, off, fname, cname)
            # le nombre de cas n'entre pas dans la clé : un résultat obtenu avec au moins o.n cas est repris
            # EN: the number of cases is not part of the key: a result obtained with at least o.n cases is reused
            k = benchcache.key(version, o.seed, off, mangled, kinds, ret, regions_of(off), fpk)
            e = cache.get(k)
            if e is not None and e["result"].get("n", 0) >= o.n and (not o.cov or "cov" in e["result"]):
                cached.append((off, e["result"], e["line"]))
            else:
                keys[off] = k
                jobs.append((fname, cname, off, mangled, kinds, ret))

    dt.word_pool()                  # générée avant le fork : partagée par les processus de test | EN: generated before the fork: shared by the test processes
    _CTX.update(emu=emu, o=o, syms=syms, sizes=sizes, regions_of=regions_of, pristine=emu.read(DATA, len(emu.pef.data)),
                code_words=sorted(a for a, (k, _) in emu.pef.relocs.items() if k == "code"))
    track_writes(emu)
    print(f"{len(jobs)} copie(s) à tester, {len(cached)} reprise(s) du cache ; {min(o.j, max(1, len(jobs)))} "
          f"processus", flush=True)
    results = {}
    n_ok = n_fail = n_unverified = 0

    def record(off, res, line, from_cache):
        nonlocal n_ok, n_fail, n_unverified
        results[f"{off:#x}"] = res
        n_ok += res["ok"]
        n_fail += bool(res["fails"] or res.get("error"))
        n_unverified += res["unverified"]
        if not line.startswith("OK") or o.v or o.motifs:
            print(("[cache] " if from_cache else "") + line, flush=True)
        if not from_cache and not res.get("error"):
            cache.put(keys[off], res, line)

    for off, res, line in cached:
        record(off, res, line, True)
    # les plus longues d'abord (durée du dernier passage connu, sinon taille de l'original) : meilleur équilibrage
    # EN: longest first (duration of the last known run, else size of the original): better balancing
    prev = {}
    for e in cache.entries.values():
        prev[e["result"].get("name")] = max(prev.get(e["result"].get("name"), 0), e["result"].get("secs", 0))
    jobs.sort(key=lambda j: -(prev.get(j[1]) or sizes.get(j[2], 0) / 1000))
    if o.j <= 1 or len(jobs) <= 1:
        for j in jobs:
            record(*test_one(j), False)
    else:
        ctx = multiprocessing.get_context("fork")
        # un processus neuf par fonction (fork, peu coûteux) : le pic de mémoire mesuré est celui de la fonction
        # EN: a new process per function (fork, cheap): the measured memory peak is that of the function
        with ctx.Pool(o.j, maxtasksperchild=1) as pool:
            for r in pool.imap_unordered(test_one, jobs, chunksize=1):
                record(*r, False)
    print(f"{n_ok} fonction(s) d'origine identique(s), {n_fail} en échec, {n_unverified} non vérifiée(s) ; "
          f"raccords vers l'original : "
          f"{', '.join(sorted(called)) or 'aucun'}")
    print(f"durée : {time.time() - t_start:.0f} s ({len(jobs)} testée(s), {len(cached)} du cache)")
    path = os.path.abspath(o.json) if o.json else os.path.join(dt.ROOT, "build/difftest.json")
    if not os.path.exists(path) or os.path.isfile(path):     # --json /dev/null : rien à écrire | EN: --json /dev/null: nothing to write
        try:
            old = json.load(open(path)) if os.path.exists(path) and os.path.getsize(path) else {}
        except ValueError:
            old = {}
        old.update(results)
        json.dump(old, open(path, "w"), indent=1, ensure_ascii=False)


if __name__ == "__main__":
    main()
