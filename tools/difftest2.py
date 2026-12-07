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
"""
import os as _os
_G4 = _os.path.join(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))), "build/unicorn-g4")
if _os.path.exists(_os.path.join(_G4, "libunicorn.2.dylib")):
    _os.environ.setdefault("LIBUNICORN_PATH", _G4)   # Unicorn fidèle au G4 (tools/build_unicorn_g4.sh)
import os
import random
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
GLOBAL_WINDOW = 64            # octets tirés au hasard autour d'une globale de taille inconnue


def load_globals():
    """Registres de globales : src/platform/r3_globals.tsv et src/<module>/globals.tsv (même format).
    Un même nom à deux adresses différentes est une erreur ; deux noms pour une adresse sont permis (alias)."""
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
    """Symboles non définis de l'ensemble des objets (un symbole défini par un autre objet n'en fait pas partie)."""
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
    dans la zone de paramètres (24 + 4k) du cadre du raccord. Un flottant réserve un mot sous CFM. Les
    flottants restent dans f1… (pas de flottant sur la pile)."""
    FRAME = 256
    moves, stack_in, gs, gc = [], [], 0, 0      # gs : rang entier SysV ; gc : mot CFM
    for k in kinds:
        if k[0] == "f":
            gc += 1
            continue
        src = ("r", 3 + gs) if gs < 8 else ("s", 8 + 4 * (gs - 8))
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
    for src, dst in stack_in:
        if src[0] == "r":
            lines.append(f"  stw {src[1]}, {dst[1]}(1)")
        else:
            lines += [f"  lwz 0, {FRAME + src[1]}(1)", f"  stw 0, {dst[1]}(1)"]
    for src, dst in sorted(moves, key=lambda m: -m[1][1]):   # du dernier au premier : pas d'écrasement
        if src[0] == "r":
            lines.append(f"  mr {dst[1]}, {src[1]}")
        else:
            lines.append(f"  lwz {dst[1]}, {FRAME + src[1]}(1)")
    lines += [f"  lis 2, {toc >> 16:#x}", f"  ori 2, 2, {toc & 0xFFFF:#x}",
              f"  lis 12, {target >> 16:#x}", f"  ori 12, 12, {target & 0xFFFF:#x}",
              "  mtctr 12", "  bctrl", f"  lwz 2, {FRAME - 12}(1)", f"  lwz 0, {FRAME + 4}(1)", "  mtlr 0",
              f"  addi 1, 1, {FRAME}", "  blr"]
    return "\n".join(lines) + "\n"


def log_imports(emu):
    """Chaque appel d'un import sans effet visible au banc (sans gestionnaire : li r3,0 ; blr, ou gestionnaire
    vide) est noté dans emu.import_log avec ses arguments connus (imports.ARGS) : sans cela, un appel oublié ou en
    trop passerait inaperçu. Les autres (memset, strcpy, sqrt…) ont un effet en mémoire ou un résultat déjà
    comparés."""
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
            e.import_log.append((name, tuple("PILE" if dt.is_stack_addr(x) else x for x in args)))
            if h:
                h(e)
        emu.handlers[code] = logged


def new_tv(emu, code):
    """Vecteur de transition créé pour le banc (fonction dont l'original n'a pas de vecteur)."""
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
    objs = icall.assemble(dt, icall.compile_sources(dt), set(idx_by_base) - set(globs))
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
        try:
            if kinds is None:
                raise ValueError(f"signature non gérée ({mangled})")
            thunks.append(thunk_asm(sym, pefemu.CODE + off, emu.toc, kinds))
            called[sym] = off
        except ValueError as e:
            # raccord impossible : l'appel s'arrête sur « trap » (faute du seul code recompilé, visible au banc)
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
    from unicorn import UC_PROT_READ, UC_PROT_EXEC
    emu.mu.mem_protect(EXTRA, pefemu.EXTRA_SIZE, UC_PROT_READ | UC_PROT_EXEC)
    nm = subprocess.run([f"{dt.LLVM}/llvm-nm", "--defined-only", elf], capture_output=True, text=True, check=True)
    syms = {l.split()[2]: int(l.split()[0], 16) for l in nm.stdout.splitlines()}
    emu.icalls.hook(emu, syms["__r3_icall"])
    return syms, globs, called


def function_globals(emu, off, size):
    """Décalages (section de données) des globales lues par le TOC dans la fonction d'origine."""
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
                if emu.pef.relocs.get(r[1], ("",))[0] != "code":
                    out.add(r[1])
            elif r is None and ins[0].startswith(("lwz", "lhz", "lha", "lbz", "lfs", "stw", "sth", "stb", "stfs")):
                out.add(slot)            # variable rangée dans la zone du TOC elle-même (pas de relocation)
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
    """Pages de la section de données écrites depuis la dernière restauration (crochet d'écriture)."""
    from unicorn import UC_HOOK_MEM_WRITE

    def hook(mu, access, addr, size, value, user):
        _DIRTY.add((addr - DATA) >> 12)
        if ((addr + size - 1 - DATA) >> 12) != ((addr - DATA) >> 12):
            _DIRTY.add((addr + size - 1 - DATA) >> 12)
    emu.mu.hook_add(UC_HOOK_MEM_WRITE, hook, begin=DATA, end=DATA + len(emu.pef.data) - 1)
    # écritures faites par les gestionnaires Python (memmove, memset…) : elles ne passent pas par le crochet
    raw_write = emu.write

    def write(addr, b):
        if DATA <= addr < DATA + len(emu.pef.data) and b:
            for pg in range((addr - DATA) >> 12, ((addr + len(b) - 1 - DATA) >> 12) + 1):
                _DIRTY.add(pg)
        raw_write(addr, b)
    emu.write = write


def restore_dirty(emu, pristine):
    """Remet la section de données dans son état d'origine, page modifiée par page modifiée."""
    for pg in list(_DIRTY):
        a = pg << 12
        emu.mu.mem_write(DATA + a, pristine[a:a + 4096])
    _DIRTY.clear()


def main():
    import argparse
    import json
    ap = argparse.ArgumentParser()
    ap.add_argument("-n", type=int, default=1000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("-v", action="store_true")
    ap.add_argument("--src")
    ap.add_argument("--build")
    ap.add_argument("--json")
    ap.add_argument("motifs", nargs="*")
    o = ap.parse_args()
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
    pristine = emu.read(DATA, len(emu.pef.data))
    track_writes(emu)
    results, n_ok, n_fail, n_unverified = {}, 0, 0, 0
    for fname, cname, offs in dt.discover():
        if o.motifs and not any(m in cname for m in o.motifs):
            continue
        if cname not in syms:
            print(f"ABSENT {cname}")
            continue
        for off in offs:
            mangled = idx.get(off)
            kinds = dt.arg_kinds(mangled) if mangled else None
            if kinds is None:
                print(f"SAUTÉ {cname} @ {off:#x}")
                continue
            dt.off_hint[0] = off
            ret = dt.return_kind(mangled, dt.original_writes_f1(off), dt.c_declares_void(fname, cname))
            # globales tirées au hasard : celles que lit la fonction d'origine (taille du registre si connue)
            sizes_by_off = {g: sz for g, sz, kind in globs.values() if kind == "data"}
            regions = sorted({(g, max(GLOBAL_WINDOW, sizes_by_off.get(g, 0)) if sizes_by_off.get(g, 0) <= 4096
                               else GLOBAL_WINDOW) for g in function_globals(emu, off, sizes[off])})
            rng = random.Random(f"{o.seed}:{off}")
            fails, nans, faults, first = 0, 0, 0, None
            useful, k = 0, -1
            # on tire jusqu'à n cas où l'original s'exécute sans faute (au plus 20 n tirages) : les fonctions
            # qui suivent plusieurs pointeurs aléatoires tombent sinon presque toujours sur une faute
            while useful < o.n and k < 20 * o.n:
                k += 1
                zone, vals = dt.make_case(rng, kinds)
                gvals = [(g, b"".join(struct.pack(">I", dt.rand_word(rng)) for _ in range((sz + 3) // 4))[:sz])
                         for g, sz in regions]
                outs = []
                for addr, cfm in ((pefemu.CODE + off, True), (syms[cname], False)):
                    restore_dirty(emu, pristine)
                    platform_handlers.reset()
                    for g, b in gvals:
                        emu.write(DATA + g, b)
                    emu.import_log = []
                    r = dt.run_one(emu, addr, vals, zone, cfm)
                    gl = b"".join(emu.read(DATA + g, sz) for g, sz in regions)
                    outs.append((r[0] + gl, r[1], r[2], r[3], list(emu.import_log)))
                if outs[0][3] is None:
                    useful += 1
                st, d = dt.compare(outs[0], outs[1], ret)
                if st == "diff":
                    fails += 1
                    first = first or (k, d, vals)
                elif st == "nan":
                    nans += 1
                elif d:
                    faults += 1
            tag = f"{cname} @ {off:#x}"
            if fails:
                k, d, vals = first
                print(f"ÉCHEC {tag} : {fails}/{o.n} ; cas {k} {vals} : {d}")
                n_fail += 1
            elif useful == 0:
                # aucun cas où l'original s'exécute sans faute : rien n'a été comparé
                print(f"NON VÉRIFIÉE {tag} : aucun cas sans faute sur {k + 1} tirés (état global à fournir)")
                n_unverified += 1
            else:
                n_ok += 1
                if o.v or o.motifs:
                    print(f"OK    {tag} ({useful} cas sans faute sur {k + 1} tirés, {len(regions)} globales)")
            results[f"{off:#x}"] = dict(name=cname, ok=not fails and useful > 0, unverified=useful == 0 and not fails,
                                        cases=useful, drawn=k + 1, fails=fails,
                                        nan_only=nans, faults=faults)
    print(f"{n_ok} fonction(s) d'origine identique(s), {n_fail} en échec, {n_unverified} non vérifiée(s) ; "
          f"raccords vers l'original : "
          f"{', '.join(sorted(called)) or 'aucun'}")
    path = os.path.abspath(o.json) if o.json else os.path.join(dt.ROOT, "build/difftest.json")
    old = json.load(open(path)) if os.path.exists(path) else {}
    old.update(results)
    json.dump(old, open(path, "w"), indent=1, ensure_ascii=False)


if __name__ == "__main__":
    main()
