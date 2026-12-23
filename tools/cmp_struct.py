#!/usr/bin/env python3
"""
cmp_struct.py MAC_GAMEDATABIN PC_GAMEDATABIN : pour chaque paire .lvl/.ptr de même taille, vérifie si les
différences Mac/PC s'expliquent par l'ordre des octets et les pointeurs seuls.

Pour chaque mot de 32 bits : identique après retournement 32 bits, ou 2×16 bits, ou octets identiques
(chaînes, octets) ; sinon, est-ce un emplacement de pointeur (listé dans le .ptr) ?

EN: cmp_struct.py MAC_GAMEDATABIN PC_GAMEDATABIN: for each .lvl/.ptr pair of the same size, checks whether
the Mac/PC differences are explained by byte order and pointers alone.
For each 32-bit word: identical after a 32-bit swap, or 2×16-bit, or identical bytes (strings, bytes);
otherwise, is it a pointer location (listed in the .ptr)?
"""
import os, struct, sys
from collections import Counter

def ptr_set(path, be):
    if not os.path.exists(path):
        return set()
    b = open(path, 'rb').read()
    f = '>' if be else '<'
    v = struct.unpack(f + '%dI' % (len(b) // 4), b)
    # .ptr : nombre de paires puis (décalage, bloc) ; on prend tous les décalages plausibles
    # EN: .ptr: number of pairs then (offset, block); all plausible offsets are taken
    return {v[i] for i in range(0, len(v) - 1)}

def word_ok(x, y):
    return x == y[::-1] or x == y or (x[:2] == y[1::-1] and x[2:] == y[3:1:-1]) or \
        (x[0] == y[1] and x[1] == y[0] and x[2:] == y[2:]) or (x[:2] == y[:2] and x[2] == y[3] and x[3] == y[2])

mac, pc = sys.argv[1], sys.argv[2]
tot = Counter()
rows = []
for d in sorted(os.listdir(mac)):
    for f in sorted(os.listdir(os.path.join(mac, d)) if os.path.isdir(os.path.join(mac, d)) else []):
        if not f.lower().endswith('.lvl'):
            continue
        a_p, b_p = os.path.join(mac, d, f), os.path.join(pc, d, f)
        if not os.path.exists(b_p) or os.path.getsize(a_p) != os.path.getsize(b_p):
            continue
        a, b = open(a_p, 'rb').read(), open(b_p, 'rb').read()
        ptrs = ptr_set(a_p[:-4] + '.ptr', True) | ptr_set(b_p[:-4] + '.ptr', False)
        c = Counter()
        for i in range(0, len(a) - 3, 4):
            x, y = a[i:i+4], b[i:i+4]
            if word_ok(x, y):
                c['ok'] += 1
            elif i in ptrs:
                c['pointeur'] += 1
            else:
                c['autre'] += 1
        tot += c
        n = sum(c.values())
        rows.append((f"{d}/{f}", len(a), c['ok'] / n, c['pointeur'] / n, c['autre'] / n))
for r in rows:
    print(f"{r[0]:28s} {r[1]:>9,}  endianness {r[2]:6.1%}  pointeurs {r[3]:6.1%}  autres {r[4]:6.2%}")
n = sum(tot.values())
print(f"TOTAL {len(rows)} fichiers, {n:,} mots : endianness {tot['ok']/n:.2%}, pointeurs {tot['pointeur']/n:.2%}, autres {tot['autre']/n:.3%}")
