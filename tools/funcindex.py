#!/usr/bin/env python3
"""
funcindex.py PSEUDO_C SORTIE.tsv : index des fonctions du fragment Mac principal d'après l'export Hex-Rays
(marqueurs « //----- (DÉCALAGE) ----- » suivis de la définition). Colonnes : décalage dans la section de code,
taille (jusqu'au marqueur suivant, tables de traceback comprises), nom décoré, prototype.

EN: funcindex.py PSEUDO_C OUTPUT.tsv: index of the functions of the main Mac fragment from the Hex-Rays export
(markers "//----- (OFFSET) -----" followed by the definition). Columns: offset in the code section,
size (up to the next marker, traceback tables included), decorated name, prototype.
"""
import re, sys
lines = open(sys.argv[1], encoding='utf-8', errors='replace').read().split('\n')
mark = re.compile(r'^//----- \(([0-9A-F]{8})\) -+$')
out = []
for i, l in enumerate(lines):
    m = mark.match(l)
    if not m:
        continue
    off = int(m.group(1), 16)
    j = i + 1
    while j < len(lines) and not lines[j].strip():
        j += 1
    proto = lines[j].strip()
    nm = re.search(r'([A-Za-z_.$][A-Za-z0-9_.$]*)\s*\(', proto)
    out.append([off, 0, nm.group(1) if nm else '?', proto])
for k in range(len(out) - 1):
    out[k][1] = out[k + 1][0] - out[k][0]
with open(sys.argv[2], 'w') as f:
    for o, s, n, p in out:
        f.write(f"{o:#08x}\t{s}\t{n}\t{p}\n")
print(len(out), 'fonctions')
