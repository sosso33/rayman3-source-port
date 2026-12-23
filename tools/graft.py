#!/usr/bin/env python3
"""
graft.py : appelle une fonction quelconque sur la mémoire réelle d'un instantané pris en jeu (« greffe ») et compare
l'original et le code recompilé, comme snaptest.py. Sert aux fonctions jamais capturées : l'instantané d'une autre
fonction, pris dans le bon niveau, fournit un état de jeu réel (objets, secteurs, IA, caméra…), et la fonction visée
y est appelée avec des arguments choisis.

  graft.py --snap /Volumes/r3env/snap_v12 --src ai_engine --build DOSSIER FONCTION INSTANTANÉ… \\
           [--set 'r3=EXPR' …] [--setup 'CODE PYTHON' …] [--stub NOM[=VAL] …] [--auto-stub] [--off 0x…]
           [--covout FICHIER] [--noret] [-v]

  INSTANTANÉ : nom d'un dossier d'instantané (ex. 0105b700_1), ou motif glob (ex. '*' : tous ceux du dossier).
  --set rN=EXPR / fN=EXPR : registre d'argument (convention CFM, comme à l'entrée de l'original), évalué en Python.
  --stub NOM[=VAL] : la fonction NOM (nom de base) rend la main tout de suite avec r3 = VAL (0 par défaut), dans les
               deux exécutions : l'original, et la copie recompilée si NOM l'est aussi dans --src (ex.
               SND_fn_vSynchroSound : le moteur de son prend un verrou du système, que le rejeu ne sert pas).
  --auto-stub : quand l'original fait un appel au noyau (verrou, horloge, son…), la fonction du jeu qui a appelé la
               bibliothèque reçoit un bouchon, et la greffe recommence (bouchons ajoutés listés à la fin).
  --setup CODE : exécuté avant chaque paire d'exécutions (après chargement des registres), pour retoucher la mémoire.
               Répétable : chaque --setup est un cas distinct, joué sur chaque instantané (couverture cumulée).
  --off 0x…   : copie visée quand la fonction a plusieurs copies dans l'original (par défaut, la première).
  --covout F  : couverture cumulée entre lancements (adresses exécutées gardées dans le fichier JSON F).
  --noret     : r3/f1 non comparés (fonction « void » en C dont l'original laisse un reste dans r3).

  ATTENTION : snaptest.compare ne compare pas les écritures entre sp − 1 Mo et sp (pile). Les entrées et sorties
  construites vont dans la page auxiliaire (m.aux) ou ailleurs hors de cette zone.

  Noms utilisables dans EXPR et CODE :
    D          base de la section de données du fragment (r2 - 0x8000)
    r          registres de l'instantané (dict : r['r3'], r['r1']…)
    rd(a), rd8(a), rd16(a)     lectures ; w32(a, v), w8(a, v), wr(a, octets) : écritures (annulées après le test)
    g('Nom')   adresse réelle d'une globale déclarée dans src/*/globals.tsv
    fn('Nom')  adresse réelle d'une fonction de l'original (nom de base, ex. fn('fn_vReinitTheMap'))
    m          la machine (snaptest.Machine)

Affiche OK / ÉCHEC / NON VÉRIFIÉE par instantané, et la couverture de l'original : part de ses instructions exécutées
sur l'ensemble des greffes menées sans faute (blocs jamais atteints listés avec -v).

EN: graft.py: calls any function on the real memory of a snapshot taken in game ("graft") and compares the
original and the rewritten code, like snaptest.py. Used for functions never captured: the snapshot of another
function, taken in the right level, provides a real game state (objects, sectors, AI, camera…), and the
target function is called there with chosen arguments.

  graft.py --snap /Volumes/r3env/snap_v12 --src ai_engine --build DIR FUNCTION SNAPSHOT… \\
           [--set 'r3=EXPR' …] [--setup 'PYTHON CODE' …] [--stub NAME[=VAL] …] [--auto-stub] [--off 0x…]
           [--covout FILE] [--noret] [-v]

  SNAPSHOT: name of a snapshot folder (e.g. 0105b700_1), or glob pattern (e.g. '*': all those in the folder).
  --set rN=EXPR / fN=EXPR: argument register (CFM convention, as on entry to the original), evaluated in Python.
  --stub NAME[=VAL]: function NAME (base name) returns at once with r3 = VAL (0 by default), in both runs:
               the original, and the rewritten copy if NAME is also in --src (e.g. SND_fn_vSynchroSound:
               the sound engine takes a system lock, which the replay does not serve).
  --auto-stub: when the original makes a kernel call (lock, clock, sound…), the game function that called the
               library gets a stub, and the graft starts over (added stubs listed at the end).
  --setup CODE: run before each pair of runs (after the registers are loaded), to patch memory.
               Repeatable: each --setup is a distinct case, played on each snapshot (cumulative coverage).
  --off 0x…   : target copy when the function has several copies in the original (default: the first).
  --covout F  : cumulative coverage across invocations (executed addresses kept in the JSON file F).
  --noret     : r3/f1 not compared ("void" function in C whose original leaves a leftover in r3).

  WARNING: snaptest.compare does not compare writes between sp − 1 MB and sp (stack). Constructed inputs and
  outputs go in the auxiliary page (m.aux) or elsewhere outside that area.

  Names usable in EXPR and CODE:
    D          base of the fragment's data section (r2 - 0x8000)
    r          snapshot registers (dict: r['r3'], r['r1']…)
    rd(a), rd8(a), rd16(a)     reads; w32(a, v), w8(a, v), wr(a, bytes): writes (undone after the test)
    g('Name')  real address of a global declared in src/*/globals.tsv
    fn('Name') real address of a function of the original (base name, e.g. fn('fn_vReinitTheMap'))
    m          the machine (snaptest.Machine)

Prints OK / ÉCHEC / NON VÉRIFIÉE per snapshot, and the coverage of the original: share of its instructions
executed over all the grafts run without fault (blocks never reached listed with -v).
"""
import argparse
import bisect
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import snaptest as st  # noqa: E402
import difftest as dt  # noqa: E402
import platform_handlers  # noqa: E402
from pefreloc import Pef  # noqa: E402
from unicorn import UC_HOOK_BLOCK  # noqa: E402
from unicorn import ppc_const as P  # noqa: E402


def globals_table():
    t = {}
    for f in glob.glob(os.path.join(dt.ROOT, "src", "*", "*.tsv")):
        for line in open(f):
            p = line.rstrip("\n").split("\t")
            if len(p) >= 2 and not p[0].startswith("#") and p[1].startswith("0x"):
                t.setdefault(p[0], int(p[1], 16))
    return t


def function_instructions(code, off, size):
    for i in range(0, size - 3, 4):
        if code[off + i:off + i + 4] == b"\0\0\0\0":
            return max(1, i // 4)
    return max(1, size // 4)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--snap", required=True)
    ap.add_argument("--src")
    ap.add_argument("--build", required=True)
    ap.add_argument("--set", action="append", default=[])
    ap.add_argument("--setup", action="append", default=[])
    ap.add_argument("--off")
    ap.add_argument("--covout")
    ap.add_argument("--noret", action="store_true")
    ap.add_argument("--stub", action="append", default=[])
    ap.add_argument("--auto-stub", action="store_true",
                    help="appel au noyau dans l'original : bouchon sur la fonction du jeu qui l'a fait, et on recommence")
    ap.add_argument("-v", action="store_true")
    ap.add_argument("function")
    ap.add_argument("snaps", nargs="+")
    o = ap.parse_args()
    if o.src:
        dt.SRC_DIRS = o.src.split(",")
    dt.BUILD = os.path.abspath(o.build)
    pef = Pef(dt.FRAGMENT)
    idx = dt.load_index()
    by_base = {}
    for off in sorted(idx):
        by_base.setdefault(dt.base_name(idx[off]), (off, idx[off]))
    files = {}
    for fname, cname, offs in dt.discover():
        for off in offs:
            files.setdefault(cname, []).append((off, fname))
    if o.function not in files:
        sys.exit(f"{o.function} : pas dans le code recompilé des dossiers {o.src or 'src/'}")
    copies = files[o.function]
    if o.off:
        copies = [c for c in copies if c[0] == int(o.off, 16)]
        if not copies:
            sys.exit(f"{o.function} : pas de copie à {o.off} (copies : "
                     f"{', '.join(hex(c[0]) for c in files[o.function])})")
    off, fname = copies[0]
    mangled = idx.get(off)
    kinds = dt.arg_kinds(mangled) if mangled else None
    if kinds is None:
        sys.exit(f"{o.function} : signature inconnue")
    ret = None if o.noret else dt.result_kind(mangled, off, fname, o.function)
    sizes = {int(l.split("\t")[0], 16): int(l.split("\t")[1]) for l in open(os.path.join(dt.ROOT, "build/functions.tsv"))}
    n_instr = function_instructions(pef.code, off, sizes.get(off, 4))
    gtab = globals_table()

    dirs = []
    for pat in o.snaps:
        dirs += sorted(d for d in glob.glob(os.path.join(o.snap, pat)) if re.match(r"[0-9a-f]{8}_\d+$", os.path.basename(d)))
    store = os.path.join(o.snap, "pages")
    image_cache = {}
    covered, ok, fail, useless = set(), 0, 0, 0
    if o.covout and os.path.exists(o.covout):
        import json
        covered = {st.CODE_BASE + off + 4 * i for i in json.load(open(o.covout)).get(f"{off:#x}", [])}
    cases = o.setup or [None]
    stub_vals = {}
    for spec in o.stub:
        n, _, v = spec.partition("=")
        stub_vals[n] = int(v, 0) if v else 0
    all_auto = set()
    ftab = sorted((int(l.split("\t")[0], 16), dt.base_name(l.split("\t")[2]))
                  for l in open(os.path.join(dt.ROOT, "build/functions.tsv")))
    fstarts, fnames = [a for a, _ in ftab], [n for _, n in ftab]
    lo = st.CODE_BASE + off
    for d in dirs:
        snap = st.Snapshot(d, store)
        m = st.Machine(snap)
        syms = st.prepare(m, snap, pef, by_base, idx, image_cache)
        D = snap.regs["r2"] - 0x8000
        env = dict(D=D, r=snap.regs, m=m, rd=m.r32, rd8=lambda a: m.read(a, 1)[0],
                   rd16=lambda a: int.from_bytes(m.read(a, 2), "big"),
                   w32=lambda a, v: m.write(a, (v & 0xFFFFFFFF).to_bytes(4, "big")),
                   w8=lambda a, v: m.write(a, bytes([v & 0xFF])), wr=lambda a, b: m.write(a, b),
                   g=lambda n: D + gtab[n], fn=lambda n: st.CODE_BASE + by_base[n][0])

        def stub_code(v):
            v &= 0xFFFFFFFF
            if v < 0x8000 or v >= 0xFFFF8000:     # li r3,v ; blr
                return (0x38600000 | (v & 0xFFFF)).to_bytes(4, "big") + bytes.fromhex("4e800020")
            return ((0x3C600000 | (v >> 16)).to_bytes(4, "big") + (0x60630000 | (v & 0xFFFF)).to_bytes(4, "big")
                    + bytes.fromhex("4e800020"))      # lis r3,hi ; ori r3,r3,lo ; blr

        def setup(stubs, case):
            platform_handlers.reset()
            m.load_regs()
            for n in stubs:                    # écritures annulées par m.restore | EN: writes undone by m.restore
                code = stub_code(stub_vals.get(n, 0))
                targets = [st.CODE_BASE + by_base[n][0]]
                if n in syms and n != o.function:
                    targets.append(syms[n])    # copie recompilée appelée directement par le code recompilé | EN: rewritten copy called directly by the rewritten code
                for at in targets:
                    m.write(at, code)
                    m.mu.ctl_remove_cache(at, at + len(code))   # sinon Unicorn garde sa traduction du code | EN: otherwise Unicorn keeps its translation of the code
            for s in o.set:
                reg, expr = s.split("=", 1)
                v = eval(expr, env)
                if reg.startswith("f"):
                    import struct
                    m.mu.reg_write(getattr(P, f"UC_PPC_REG_FPR{reg[1:]}"),
                                   struct.unpack("<Q", struct.pack("<d", float(v)))[0])
                else:
                    m.mu.reg_write(getattr(P, f"UC_PPC_REG_{reg[1:]}"), v & 0xFFFFFFFF)
            if case:
                exec(case, env)
            sp = m.mu.reg_read(P.UC_PPC_REG_1)
            return sp

        run_cov = set()

        def on_block(mu, addr, size, user):
            run_cov.update(range(addr, addr + size, 4))

        def caller_into_system():
            """Fonction du jeu qui a appelé la bibliothèque du système où l'original vient de faire un appel au
            noyau : la plus profonde dont une adresse de retour est dans le code du jeu.

            EN: Game function that called the system library where the original has just made a kernel call: the
            deepest one with a return address in the game code."""
            code_end = st.CODE_BASE + len(pef.code)
            rets = [m.mu.reg_read(P.UC_PPC_REG_LR)]
            sp = m.mu.reg_read(P.UC_PPC_REG_1)
            for _ in range(32):
                try:
                    sp = m.r32(sp)
                    rets.append(m.r32(sp + 8))
                except Exception:
                    break
            for ra in rets:
                if st.CODE_BASE <= ra < code_end:
                    o_ = ra - st.CODE_BASE
                    i = bisect.bisect_right(fstarts, o_) - 1
                    return fnames[i] if i >= 0 else None
            return None

        stubs = list(stub_vals)

        def run_case(case):
            """Une paire d'exécutions (original, recompilé) ; bouchons automatiques au besoin.
            EN: One pair of runs (original, rewritten); automatic stubs if needed."""
            nonlocal stubs
            while True:
                run_cov.clear()
                h = m.mu.hook_add(UC_HOOK_BLOCK, on_block, begin=lo, end=lo + 4 * n_instr - 1)
                try:
                    sp = setup(stubs, case)
                    a = m.run(lo)
                    who = caller_into_system() if a[3] and "interruption 8" in a[3] else None
                    m.restore()
                finally:
                    m.mu.hook_del(h)
                if (o.auto_stub and who and who != o.function and who in by_base and who not in stubs
                        and len(stubs) < 32):
                    stubs.append(who)
                    continue
                break
            setup(stubs, case)
            st.sysv_regs_from_cfm(m, kinds, current=True)
            b = m.run(syms[o.function])
            m.restore()
            return a, st.compare(m, a, b, ret, sp, len(kinds))

        for ci, case in enumerate(cases):
            a, (stat, det) = run_case(case)
            name = os.path.basename(d) + (f" cas {ci}" if len(cases) > 1 else "")
            if stat == "diff":
                fail += 1
                print(f"ÉCHEC {name} : {det}")
            elif a[3] is not None:
                useless += 1
                print(f"NON VÉRIFIÉE {name} : faute de l'original ({a[3]})")
            else:
                ok += 1
                covered |= run_cov
                if o.v:
                    print(f"OK    {name}")
        all_auto |= {n for n in stubs if n not in stub_vals}
    if o.covout:
        import json
        old = json.load(open(o.covout)) if os.path.exists(o.covout) else {}
        old[f"{off:#x}"] = sorted((a - lo) // 4 for a in covered)
        json.dump(old, open(o.covout, "w"))
    if all_auto:
        print("bouchons ajoutés (appels au noyau dans l'original) : " + ", ".join(sorted(all_auto)))
    print(f"{o.function} @ {off:#x} : {ok} identique(s), {fail} en échec, {useless} sans exécution utile ; "
          f"couverture de l'original {len(covered) / n_instr:.0%} ({len(covered)}/{n_instr} instructions)")
    if o.v and ok:
        missing = [lo + 4 * i for i in range(n_instr) if lo + 4 * i not in covered]
        runs, start = [], None
        for i, a in enumerate(missing):
            if start is None:
                start = a
            if i + 1 == len(missing) or missing[i + 1] != a + 4:
                runs.append((start - st.CODE_BASE, a - st.CODE_BASE))
                start = None
        print("jamais exécutées (décalages) : " + ", ".join(f"{x:#x}-{y:#x}" for x, y in runs[:40]))
    sys.exit(1 if fail else 0)


if __name__ == "__main__":
    main()
