#!/usr/bin/env python3
"""cmp_data.py MAC_GAMEDATABIN PC_GAMEDATABIN : compare les fichiers communs (noms sans casse).
EN: cmp_data.py MAC_GAMEDATABIN PC_GAMEDATABIN: compares the common files (case-insensitive names)."""
import hashlib, os, sys
from collections import Counter
def index(root):
    out = {}
    for d, _, fs in os.walk(root):
        for f in fs:
            if f.startswith('.'): continue
            p = os.path.join(d, f)
            out[os.path.relpath(p, root).lower()] = p
    return out
def h(p): return hashlib.sha1(open(p, 'rb').read()).hexdigest()
mac, pc = index(sys.argv[1]), index(sys.argv[2])
st = Counter(); diff = []
for k in sorted(set(mac) | set(pc)):
    if k not in mac: st['PC seul'] += 1; print('PC seul  ', k); continue
    if k not in pc: st['Mac seul'] += 1; print('Mac seul ', k); continue
    a, b = mac[k], pc[k]
    if os.path.getsize(a) == os.path.getsize(b) and h(a) == h(b): st['identique'] += 1
    else:
        st['différent'] += 1; diff.append((k, os.path.getsize(a), os.path.getsize(b)))
for k, sa, sb in diff: print(f'différent {k:40s} mac {sa:>11,d}  pc {sb:>11,d}')
print(dict(st))
