#!/usr/bin/env python3
"""reach.py : fonctions atteignables du fragment Mac. Racines : vecteurs de transition et pointeurs vers le code
dans la section de données (point d'entrée, initialiseurs, pointeurs de fonction, tables). Arêtes : bl directs,
et pointeurs vers le code chargés par le TOC. Écrit build/reach.tsv (décalage, nom, atteint, nb d'appelants).

EN: reach.py: reachable functions of the Mac fragment. Roots: transition vectors and pointers to code in the data
section (entry point, initializers, function pointers, tables). Edges: direct bl, and pointers to code loaded
through the TOC. Writes build/reach.tsv (offset, name, reached, number of callers)."""
import os, re, sys
from collections import defaultdict
sys.path.insert(0, os.path.dirname(__file__))
import ppcdis
from pefreloc import Pef
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
p = Pef(os.path.join(ROOT, '../mac/fragments/00_Rayman_3.pef'))
LST = ppcdis.code_listing(p, os.path.join(ROOT, 'build/code.dis.pkl'))
funcs = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'build/functions.tsv'))]
starts = sorted(int(f[0], 16) for f in funcs)
name = {int(f[0], 16): f[2] for f in funcs}
size = {int(f[0], 16): int(f[1]) for f in funcs}
import bisect
def owner(a):
    i = bisect.bisect_right(starts, a) - 1
    return starts[i] if i >= 0 else None
edges = defaultdict(set)
callers = defaultdict(set)
for o in starts:
    for i in ppcdis.insns(p, LST, o, size[o]):
        if i.mnemonic in ('bl', 'b', 'bla') and i.op_str.startswith('0x'):
            t = owner(int(i.op_str, 16))
            if t is not None and t != o:
                edges[o].add(t); callers[t].add(o)
roots = set()
for off, (kind, val) in p.relocs.items():      # tout pointeur vers le code dans les données | EN: every pointer to code in the data
    if kind == 'code':
        t = owner(val)
        if t is not None and val == t:
            roots.add(t)
seen, stack = set(), list(roots)
while stack:
    f = stack.pop()
    if f in seen: continue
    seen.add(f); stack.extend(edges[f])
with open(os.path.join(ROOT, 'build/reach.tsv'), 'w') as fo:
    for o in starts:
        fo.write(f"{o:#08x}\t{name[o]}\t{int(o in seen)}\t{len(callers[o])}\n")
print(f"{len(starts)} fonctions, {len(roots)} racines, {len(seen)} atteignables, {len(starts) - len(seen)} mortes")
