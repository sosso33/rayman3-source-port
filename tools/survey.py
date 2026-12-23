#!/usr/bin/env python3
"""survey.py : classe les fonctions du fragment Mac — appels (bl), lectures par le TOC (constantes du code /
données / imports), taille. Écrit build/survey.tsv ; affiche les feuilles pures par module.

EN: survey.py: classifies the functions of the Mac fragment — calls (bl), reads through the TOC (code constants /
data / imports), size. Writes build/survey.tsv; prints the pure leaves per module."""
import os, re, struct, sys
from collections import Counter, defaultdict
sys.path.insert(0, os.path.dirname(__file__))
import ppcdis
from pefreloc import Pef
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
p = Pef(os.path.join(ROOT, '../mac/fragments/00_Rayman_3.pef'))
LST = ppcdis.code_listing(p, os.path.join(ROOT, 'build/code.dis.pkl'))
funcs = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'build/functions.tsv'))]
starts = {int(f[0], 16): f[2] for f in funcs}
# glue CFM : lwz r12,x(r2) ; stw r2,20(r1) ; lwz r0,0(r12) ; ... bctr  -> import
# EN: CFM glue: lwz r12,x(r2) ; stw r2,20(r1) ; lwz r0,0(r12) ; ... bctr  -> import
def glue_target(off):
    w = struct.unpack('>4I', p.code[off:off + 16])
    if w[0] >> 16 == 0x8182 and w[1] == 0x90410014:
        d = struct.unpack('>h', p.code[off + 2:off + 4])[0]
        r = p.relocs.get(0x8000 + d)
        return r
    return None
rows = []
for off, size, name, proto in funcs:
    o, n = int(off, 16), int(size)
    calls, toc = [], Counter()
    ninsn = 0
    for i in ppcdis.insns(p, LST, o, n):
        ninsn += 1
        if i.mnemonic in ('bl', 'b') and i.op_str.startswith('0x') and (
                i.mnemonic == 'bl' or not (o <= int(i.op_str, 16) < o + n)):
            t = int(i.op_str, 16)
            g = glue_target(t)
            calls.append(('import:' + g[1]) if g and g[0] == 'import' else
                         ('ptr:' + starts.get(t, hex(t))) if g else starts.get(t, f'?{t:#x}'))
        m = re.search(r'(-?0x[0-9a-f]+|-?\d+)\(r2\)', i.op_str)
        if m:
            r = p.relocs.get(0x8000 + int(m.group(1), 0))
            toc[r[0] if r else 'data'] += 1   # sans relocation : variable dans la zone du TOC | EN: without relocation: variable in the TOC area
        if i.mnemonic == 'blr' and p.code[i.address + 4:i.address + 8] == b'\0\0\0\0':
            break
    rows.append((o, ninsn, name, calls, toc))
with open(os.path.join(ROOT, 'build/survey.tsv'), 'w') as f:
    for o, ni, name, calls, toc in rows:
        f.write(f"{o:#08x}\t{ni}\t{name}\t{','.join(calls)}\t{dict(toc)}\n")
def mod(n):
    m = re.match(r'\.?([A-Z][A-Z0-9]+)_', n); return m.group(1) if m else 'autre'
leaf = defaultdict(list)
for o, ni, name, calls, toc in rows:
    if not calls and toc.get('data', 0) == 0 and toc.get('import', 0) == 0:
        leaf[mod(name)].append((ni, name))
print('feuilles pures (sans appel, sans donnée globale) :', sum(len(v) for v in leaf.values()))
for m, v in sorted(leaf.items(), key=lambda kv: -len(kv[1]))[:25]:
    print(f"  {m:8s} {len(v):4d}  instr. {sum(x[0] for x in v):6d}")
