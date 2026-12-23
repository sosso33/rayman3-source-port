#!/usr/bin/env python3
"""Graphe d'appels du fragment Mac : appels directs (bl/b), adresses de fonctions prises par le TOC
(lwz rX,d(r2) -> vecteur de transition), tables de pointeurs de fonctions dans les données (entrées situées
entre une adresse chargée par le TOC et la suivante). Les fonctions des tables de l'IA ne reçoivent pas d'arêtes
par pointeur (elles sont des déclencheurs). Écrit graph.pkl.

EN: Call graph of the Mac fragment: direct calls (bl/b), function addresses taken through the TOC
(lwz rX,d(r2) -> transition vector), function pointer tables in the data (entries located between an address
loaded through the TOC and the next). The functions of the AI tables receive no pointer edges (they are
triggers). Writes graph.pkl."""
import bisect, json, os, pickle, re, sys
from collections import defaultdict
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../..'))
sys.path.insert(0, ROOT + '/tools')
import ppcdis
from pefreloc import Pef

p = Pef(ROOT + '/../mac/fragments/00_Rayman_3.pef')
lst = ppcdis.code_listing(p, ROOT + '/build/code.dis.pkl')
rows = [l.rstrip('\n').split('\t') for l in open(ROOT + '/build/functions.tsv') if l.strip()]
starts = sorted(int(r[0], 16) for r in rows)
name = {int(r[0], 16): r[2].split('__')[0].lstrip('.') for r in rows}
full = {int(r[0], 16): r[2] for r in rows}
size = {int(r[0], 16): int(r[1]) for r in rows}


def owner(a):
    i = bisect.bisect_right(starts, a) - 1
    return starts[i] if i >= 0 else None


R = p.relocs
tv = {a: v for a, (k, v) in R.items() if k == 'code' and R.get(a + 4) == ('data', 0x8000)}

# IA
idmap = json.load(open(ROOT + '/build/ai_idmap.json'))
ai_ids = defaultdict(set)      # fonction -> {"kind:id"} | EN: function -> {"kind:id"}
for kind, ids in idmap.items():
    if kind == 'metaaction':
        continue                      # table de l'idmap fausse (pas de 20 octets) : relue ci-dessous | EN: idmap table wrong (step of 20 bytes): reread below
    for i, off in ids.items():
        o = owner(off)
        ai_ids[o].add(f'{kind}:{i}')


def tvfun(slot):
    r = R.get(slot)
    if r and r[0] == 'data' and r[1] in tv:
        return owner(tv[r[1]])
    return None


EXTRA = [('type', 0xf648, 4, 42, (0,)), ('operator', 0xf1bc, 4, 29, (0,)),
         ('field', 0xf284, 12, 20, (0, 4)), ('fieldtype', 0xf374, 12, 5, (0, 4)),
         ('dsgvartype', 0xf3b0, 12, 29, (0, 4)), ('metaaction', 0xccf8, 20, 13, (0, 4))]
for kind, base, stride, n, subs in EXTRA:
    for i in range(n):
        for s in subs:
            o = tvfun(base + stride * i + s)
            if o is not None:
                ai_ids[o].add(f'{kind}:{i}')
ai_funcs = set(ai_ids)

direct = defaultdict(set)
tocload = defaultdict(set)        # f -> adresses de données chargées par le TOC | EN: f -> data addresses loaded through the TOC
toc_targets = set()
for f in starts:
    for ins in ppcdis.insns(p, lst, f, size[f]):
        if ins.mnemonic in ('bl', 'b', 'bla') and ins.op_str.startswith('0x'):
            t = owner(int(ins.op_str, 16))
            if t is not None and t != f:
                direct[f].add(t)
        m = re.search(r'(-?0x[0-9a-f]+|-?\d+)\(r2\)', ins.op_str)
        if m and ins.mnemonic.startswith('lwz'):
            slot = 0x8000 + int(m.group(1), 0)
            r = R.get(slot)
            if r and r[0] == 'data':
                tocload[f].add(r[1])
                toc_targets.add(r[1])
tt_sorted = sorted(toc_targets | set(tv))

fptr = defaultdict(set)      # f -> fonctions dont f prend l'adresse (vecteur direct) | EN: f -> functions whose address f takes (direct vector)
table = defaultdict(set)     # f -> fonctions rangées dans une table chargée par f | EN: f -> functions stored in a table loaded by f
table_of = {}                # (adresse de table) -> fonctions | EN: (table address) -> functions
tvptr_slots = sorted(a for a, (k, v) in R.items() if k == 'data' and v in tv and v != 0x8000)


def table_entries(base):
    if base in table_of:
        return table_of[base]
    i = bisect.bisect_right(tt_sorted, base)
    end = tt_sorted[i] if i < len(tt_sorted) else base + 0x10000
    end = min(end, base + 0x8000)
    out = set()
    j = bisect.bisect_left(tvptr_slots, base)
    while j < len(tvptr_slots) and tvptr_slots[j] < end:
        out.add(owner(tv[R[tvptr_slots[j]][1]]))
        j += 1
    table_of[base] = out
    return out


for f, addrs in tocload.items():
    for a in addrs:
        if a in tv:
            t = owner(tv[a])
            if t not in ai_funcs and t != f:
                fptr[f].add(t)
        else:
            for t in table_entries(a):
                if t not in ai_funcs and t != f:
                    table[f].add(t)

# racines : vecteurs principal/initialisation, exports ; vecteurs jamais pris par code ni table
# EN: roots: main/init vectors, exports; vectors never taken by code nor table
roots = set()
for v in (p.main_tv, p.init_tv):
    if v is not None and v in tv:
        roots.add(owner(tv[v]))
taken = set()
for d in (fptr, table):
    for s in d.values():
        taken |= s
# vecteurs pointés par des données non attribuées à un chargeur TOC : racines « données »
# EN: vectors pointed to by data not attributed to a TOC load: "data" roots
covered = set()
for base, fs in table_of.items():
    covered |= fs
data_roots = set()
for a in tvptr_slots:
    t = owner(tv[R[a][1]])
    if t in ai_funcs:
        continue
    # slot inside TOC loaded directly ?
    if t not in taken:
        data_roots.add(t)
pickle.dump(dict(starts=starts, name=name, full=full, size=size, direct=dict(direct), fptr=dict(fptr),
                 table=dict(table), ai_ids=dict(ai_ids), roots=roots, data_roots=data_roots,
                 tv=tv), open(os.path.dirname(os.path.abspath(__file__)) + '/graph.pkl', 'wb'))
print(len(starts), 'fonctions;', sum(len(v) for v in direct.values()), 'directs;',
      sum(len(v) for v in fptr.values()), 'par adresse;', sum(len(v) for v in table.values()), 'par table;',
      len(roots), 'racines;', len(data_roots), 'racines données')
