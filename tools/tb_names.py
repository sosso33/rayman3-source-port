#!/usr/bin/env python3
"""
tb_names.py [--write] : reconstruit build/functions.tsv (export d'IDA) d'après les tables de traceback que
CodeWarrior place après le code de chaque fonction (longueur sur 16 bits, puis « .nom_décoré »).
  - IDA a fusionné environ 400 fonctions avec leur voisine (une entrée en couvre jusqu'à 11) : chaque entrée est
    coupée à la fin de chaque table de traceback qu'elle contient ; la fonction suivante commence au premier mot
    non nul aligné sur 16 octets ;
  - une entrée sans nom (« ? », « sub_… ») ou au nom tronqué prend celui de sa table.
Les débuts d'entrée d'IDA sont conservés (le code déjà écrit et le banc s'y réfèrent). Sans --write : bilan seul ;
avec --write : réécrit build/functions.tsv (original gardé dans build/functions.tsv.ida).
"""
import bisect
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from pefreloc import Pef  # noqa: E402

TSV = os.path.join(ROOT, "build/functions.tsv")
TB_NAME = re.compile(rb"\.[A-Za-z_][A-Za-z0-9_<>,:.$~]{2,}")


def tracebacks(code):
    """[(fin de la table, nom décoré)] : nom précédé de sa longueur sur 16 bits."""
    out = []
    for m in TB_NAME.finditer(code):
        if int.from_bytes(code[m.start() - 2:m.start()], "big") == len(m.group(0)):
            out.append(((m.end() + 3) & ~3, m.group(0)[1:].decode()))
    return out


def next_start(code, end, limit):
    a = (end + 15) & ~15
    while a < limit and code[a:a + 4] == b"\0\0\0\0":
        a += 16
    return a


def main():
    write = "--write" in sys.argv
    p = Pef(os.path.join(ROOT, "../mac/fragments/00_Rayman_3.pef"))
    code = p.code
    src = TSV + ".ida" if os.path.exists(TSV + ".ida") else TSV
    rows = [l.split("\t") for l in open(src).read().split("\n") if l.strip()]
    tbs = tracebacks(code)
    ends = [e for e, _ in tbs]
    out, split, renamed = [], 0, 0
    for r in rows:
        off, size = int(r[0], 16), int(r[1])
        lo, hi = bisect.bisect_left(ends, off + 1), bisect.bisect_right(ends, off + size)
        starts, names, start = [], [], off
        for e, name in tbs[lo:hi]:
            if start >= off + size:
                break
            starts.append(start)
            names.append(name)
            start = next_start(code, e, off + size)
        # taille = jusqu'au début de la suivante, remplissage compris (convention d'IDA) ; le dernier morceau va
        # jusqu'à la fin de l'entrée d'IDA (une fin sans table lui reste rattachée)
        bounds = starts[1:] + [off + size]
        pieces = [(s, b - s, n) for s, b, n in zip(starts, bounds, names)]
        if not pieces:
            out.append(r)
            continue
        split += len(pieces) - 1
        for i, (s, sz, name) in enumerate(pieces):
            if i == 0:
                q = list(r)
                q[1] = str(sz)
                if q[2] == "?" or q[2].startswith("sub_") or not q[2].split("__")[0]:
                    renamed += q[2] != name
                    q[2] = name
                out.append(q)
            else:
                out.append([f"{s:#08x}", str(sz), name, ""])
    print(f"{len(rows)} entrées d'IDA -> {len(out)} fonctions ({split} séparées, {renamed} renommées)")
    if write:
        if not os.path.exists(TSV + ".ida"):
            shutil.copy(TSV, TSV + ".ida")
        open(TSV, "w").write("\n".join("\t".join(r) for r in out) + "\n")


if __name__ == "__main__":
    main()
