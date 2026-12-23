#!/usr/bin/env python3
"""
fundump.py [--indirect] [--imports] [--unnamed] [--only FICHIER] MODULE [MODULE…] : fonctions du fragment Mac à recompiler (pas encore dans
src/), avec appels et variables globales. Imports (bibliothèques du système) : exclus par défaut, inclus avec
--imports (« -> import NOM », nom C à écrire si différent ; tools/imports.py). Appels indirects (pointeur de fonction par __ptr_glue, bctrl) : exclus
par défaut, inclus avec --indirect (le banc les suit : tools/icall.py). Module « - » : fonctions sans préfixe de
module ni classe C++ (interprète et fonctions de l'IA : fn_…).

Regroupées par code identique (les cibles d'appel sont ramenées au nom de la fonction appelée : les copies
d'une même fonction source ont des adresses d'appel différentes). Pour chaque groupe : décalages, nom décoré,
paramètres démêlés, puis l'assembleur annoté :
  - appels : « -> NomDeLaFonction » (et « [recompilée] » si elle existe déjà dans src/) ;
  - lectures par le TOC : constante (valeurs), globale (« données+0x… », avec son nom si un registre la
    connaît), variable rangée dans la zone du TOC (« zone du TOC, données+0x… »).
Ordre : les appelées avant les appelantes (dans un même module), pour écrire de bas en haut.

EN: fundump.py [--indirect] [--imports] [--unnamed] [--only FILE] MODULE [MODULE…]: functions of the Mac fragment
left to rewrite (not yet in src/), with calls and global variables. Imports (system libraries): excluded by
default, included with --imports ("-> import NAME", C name to write if different; tools/imports.py). Indirect
calls (function pointer through __ptr_glue, bctrl): excluded by default, included with --indirect (the test
bench follows them: tools/icall.py). Module "-": functions with no module prefix nor C++ class (interpreter
and AI functions: fn_…).

Grouped by identical code (call targets are reduced to the name of the called function: the copies of a same
source function have different call addresses). For each group: offsets, decorated name, demangled
parameters, then the annotated assembly:
  - calls: "-> FunctionName" (and "[recompilée]" if it already exists in src/);
  - reads through the TOC: constant (values), global ("données+0x…", with its name if a registry knows it),
    variable stored in the TOC area ("zone du TOC, données+0x…").
Order: callees before callers (within a same module), to write from the bottom up.
"""
import glob
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
import cw_demangle  # noqa: E402
import ppcdis  # noqa: E402
from pefreloc import Pef  # noqa: E402

p = Pef(os.path.join(ROOT, "../mac/fragments/00_Rayman_3.pef"))
LST = ppcdis.code_listing(p, os.path.join(ROOT, "build/code.dis.pkl"))
funcs = [l.rstrip("\n").split("\t") for l in open(os.path.join(ROOT, "build/functions.tsv"))]
name_at = {int(f[0], 16): f[2] for f in funcs}
size_at = {int(f[0], 16): int(f[1]) for f in funcs}
starts = sorted(name_at)
FPR_SAVE, FPR_RESTORE = 0x28FD70, 0x28FDC0   # __save_fpr / __restore_fpr : stfd / lfd f14…f31, entrée au milieu | EN: __save_fpr / __restore_fpr: stfd / lfd f14…f31, entry in the middle
PTR_GLUE = 0x2954F0         # __ptr_glue : appel par vecteur de transition (pointeur de fonction CFM) | EN: __ptr_glue: call through a transition vector (CFM function pointer)


def written_offsets():
    w, names = set(), set()
    for f in glob.glob(os.path.join(ROOT, "src/**/*.c"), recursive=True):
        txt = open(f).read()
        for m in re.finditer(r"/\*\s*((?:0x[0-9a-f]+[ ,]*)+)", txt):
            w |= {int(x, 16) for x in re.findall(r"0x[0-9a-f]+", m.group(1))}
    return w


def known_globals():
    g = {}
    for f in glob.glob(os.path.join(ROOT, "src/**/*.tsv"), recursive=True):
        for line in open(f):
            line = line.split("#")[0].strip()
            if line:
                parts = line.split("\t")
                if len(parts) >= 2 and not parts[1].startswith("code:"):
                    g[hex(int(parts[1], 0))] = parts[0]
    return g


def glue_target(off):
    """Code de raccord CFM (appel inter-fragment) : -> ('import', nom) ou None.
    EN: CFM glue code (inter-fragment call): -> ('import', name) or None."""
    w = p.code[off:off + 8]
    if len(w) == 8 and w[:2] == b"\x81\x82" and w[4:] == b"\x90\x41\x00\x14":
        d = struct.unpack(">h", w[2:4])[0]
        return p.relocs.get(0x8000 + d)
    return None


def base(n):
    n = re.sub(r"_\d+$", "", n)
    return n


def analyse(o):
    body = ppcdis.func_body(LST, p.code, o, size_at[o])
    calls, imports, indirect, toc = [], False, False, []
    for a, mn, ops in body:
        if mn == "bl" and ops.startswith("0x") and int(ops, 16) == PTR_GLUE:
            indirect = True                 # appel par pointeur de fonction (__ptr_glue de CodeWarrior) | EN: call through a function pointer (CodeWarrior's __ptr_glue)
        if mn in ("bl", "b") and ops.startswith("0x"):
            t = int(ops, 16)
            if o <= t < o + size_at[o] and mn == "b":
                continue
            g = glue_target(t)
            if g:
                imports = True
            elif t in name_at:
                calls.append(t)
                if name_at[t].startswith("sub_") and t != PTR_GLUE:
                    indirect = True         # fonction sans nom : pas de raccord possible pour l'instant | EN: unnamed function: no glue possible for now
        if mn in ("bctrl", "bcctrl") or (mn == "bctr" and any(x[1] == "mtctr" for x in body)):
            indirect = True
        m = re.search(r"(-?0x[0-9a-f]+|-?\d+)\(r2\)", ops)
        if m:
            r = p.relocs.get(0x8000 + int(m.group(1), 0))
            if r and r[0] == "import":
                imports = True
            toc.append(r)
    return body, calls, imports, indirect


# nom à écrire dans le code de référence pour un import qui n'est pas appelé par son propre nom (tools/imports.py)
# EN: name to write in the reference code for an import that is not called by its own name (tools/imports.py)
C_NAME = {"BlockMoveData": "R3_MemMove(destination, source, taille) : ordre inverse", "__nw__FUl": "R3_New",
          "__nwa__FUl": "R3_NewArray", "__dl__FPv": "R3_Delete", "__dla__FPv": "R3_DeleteArray"}

LIBS = re.compile(r"\.?(png_|jpeg_|jinit_|jcopy_|jdiv_|jround_|jzero_|emit_|start_|finish_|process_|"
                  r"iterator|node_base|__)")


def module_of(nm):
    m = re.match(r"\.?([A-Z][A-Z0-9]+)_", nm)
    if m:
        return m.group(1)
    if LIBS.match(nm):
        return None                         # bibliothèques publiques (libpng, libjpeg), runtime C++ | EN: public libraries (libpng, libjpeg), C++ runtime
    if nm.startswith("sub_") or re.search(r"__(Q\d|\d+[A-Za-z_])", nm.split("__F")[0] + "__"):
        return None                         # sans nom, ou méthode C++ (Classe::méthode) | EN: unnamed, or C++ method (Class::method)
    if re.search(r"__\d+[A-Za-z_]\w*F", nm) or re.search(r"__Q\d", nm):
        return None
    return "-"


def unnamed_ok(calls):
    """Pas d'appel vers une fonction sans nom (sub_…, hors __ptr_glue) : pas de raccord possible.
    EN: No call to an unnamed function (sub_…, other than __ptr_glue): no glue possible."""
    return not any(name_at[c].startswith("sub_") and c != PTR_GLUE for c in calls)


def main():
    args = sys.argv[1:]
    with_indirect = "--indirect" in args
    with_imports = "--imports" in args
    with_unnamed = "--unnamed" in args       # garde aussi les fonctions qui appellent une fonction sans nom (sub_…) | EN: also keeps the functions that call an unnamed function (sub_…)
    only = None
    if "--only" in args:                     # --only FICHIER : noms de base à garder (un par ligne) | EN: --only FILE: base names to keep (one per line)
        i = args.index("--only")
        only = {l.split()[0] for l in open(args[i + 1]) if l.strip()}
        del args[i:i + 2]
    mods = [a for a in args if a not in ("--indirect", "--imports", "--unnamed")]
    written = written_offsets()
    gnames = known_globals()
    recompiled = {base(name_at[o]).split("__F")[0] for o in written if o in name_at}
    sel = []
    for o in starts:
        if o in written:
            continue
        if only is not None:
            if base(name_at[o]).split("__F")[0] not in only and name_at[o] not in only:
                continue
        elif module_of(name_at[o]) not in mods:
            continue
        body, calls, imports, indirect = analyse(o)
        if (imports and not with_imports) or (indirect and not (with_indirect and (with_unnamed or unnamed_ok(calls)))):
            continue
        if not with_unnamed and not unnamed_ok(calls):
            continue
        sel.append((o, body, calls))
    # ordre : appelées d'abord (tri topologique simple sur les appels internes à la sélection)
    # EN: order: callees first (simple topological sort over the calls internal to the selection)
    inside = {o for o, _, _ in sel}
    order, seen = [], set()
    deps = {o: [c for c in calls if c in inside and c != o] for o, _, calls in sel}

    def visit(o, stack=()):
        if o in seen or o in stack:
            return
        for c in deps[o]:
            visit(c, stack + (o,))
        seen.add(o)
        order.append(o)
    for o, _, _ in sel:
        visit(o)
    info = {o: (b, c) for o, b, c in sel}
    groups = {}
    for o in order:
        body, calls = info[o]
        key = []
        for a, mn, ops in body:
            if mn in ("bl", "b") and ops.startswith("0x") and int(ops, 16) in name_at:
                key.append(mn + " " + base(name_at[int(ops, 16)]))
            elif mn.startswith("b") and ops.split(",")[-1].strip().startswith("0x"):
                key.append(mn + " +" + str(int(ops.split(",")[-1], 16) - o))
            else:
                key.append(mn + " " + ops)
        groups.setdefault("\n".join(key), []).append(o)
    for key, offs in groups.items():
        o = offs[0]
        nm = base(name_at[o])
        print("### " + " ".join(f"{x:#x}" for x in offs) + f"  {nm}")
        sig = cw_demangle.parse(nm)
        if sig:
            print("    (" + ", ".join(cw_demangle.render(t) for t in sig.params) + ")")
        for a, mn, ops in info[o][0]:
            note = ""
            g = glue_target(int(ops, 16)) if mn in ("bl", "b") and ops.startswith("0x") else None
            if g:
                note = f"  ; -> import {g[1]}" + (f" (écrire {C_NAME[g[1]]})" if g[1] in C_NAME else "")
            elif mn == "bl" and ops.startswith("0x") and int(ops, 16) == PTR_GLUE:
                note = "  ; appel indirect : r12 = pointeur de fonction (vecteur de transition)"
            elif mn == "bl" and ops.startswith("0x") and FPR_SAVE <= int(ops, 16) < FPR_SAVE + 0x48:
                note = (f"  ; sauvegarde des flottants f{14 + (int(ops, 16) - FPR_SAVE) // 4}-f31 (prologue du "
                        f"compilateur : rien à écrire en C)")
            elif mn == "bl" and ops.startswith("0x") and FPR_RESTORE <= int(ops, 16) < FPR_RESTORE + 0x48:
                note = (f"  ; restauration des flottants f{14 + (int(ops, 16) - FPR_RESTORE) // 4}-f31 (épilogue "
                        f"du compilateur : rien à écrire en C)")
            elif mn in ("bl", "b") and ops.startswith("0x") and int(ops, 16) in name_at and not (
                    o <= int(ops, 16) < o + size_at[o]):
                callee = base(name_at[int(ops, 16)])
                cname = callee.split("__F")[0]
                note = f"  ; -> {callee}" + ("  [recompilée]" if cname in recompiled else "")
            m = re.search(r"(-?0x[0-9a-f]+|-?\d+)\(r2\)", ops)
            if m:
                slot = 0x8000 + int(m.group(1), 0)
                r = p.relocs.get(slot)
                if r is None:
                    note = f"  ; zone du TOC, données+{slot:#x}" + (f" = {gnames[hex(slot)]}" if hex(slot) in gnames else "")
                elif r[0] == "code":
                    vals = struct.unpack(">4f", p.code[r[1]:r[1] + 16])
                    raw = p.code[r[1]:r[1] + 24]
                    s = raw.split(b"\0")[0]
                    txt = f' chaîne "{s.decode("latin1")}"' if len(s) >= 3 and all(32 <= c < 127 for c in s) else ""
                    note = f"  ; constante code+{r[1]:#x} {vals}{txt}"
                elif r[0] == "data":
                    note = f"  ; globale données+{r[1]:#x}" + (f" = {gnames[hex(r[1])]}" if hex(r[1]) in gnames else "")
            print(f"  {a:06x}  {mn:8s} {ops}{note}")


if __name__ == "__main__":
    main()
