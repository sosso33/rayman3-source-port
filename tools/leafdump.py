#!/usr/bin/env python3
"""leafdump.py MODULE [MODULE…] : feuilles pures du module (sans appel ni donnée globale, d'après
build/survey.tsv), regroupées par code machine identique, avec signature démêlée et désassemblage annoté.
Les fonctions déjà écrites dans src/ sont omises.

EN: leafdump.py MODULE [MODULE…]: pure leaf functions of the module (no call nor global data, from
build/survey.tsv), grouped by identical machine code, with demangled signature and annotated disassembly.
Functions already written in src/ are omitted."""
import os, re, struct, sys
sys.path.insert(0, os.path.dirname(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
import ppcdis, cw_demangle
from pefreloc import Pef
import glob
p = Pef(os.path.join(ROOT, '../mac/fragments/00_Rayman_3.pef'))
LST = ppcdis.code_listing(p, os.path.join(ROOT, 'build/code.dis.pkl'))
written = set()
for f in glob.glob(os.path.join(ROOT, 'src/**/*.c'), recursive=True):
    for m in re.finditer(r'/\*\s*((?:0x[0-9a-f]+[ ,]*)+)', open(f).read()):
        written |= {int(x, 16) for x in re.findall(r'0x[0-9a-f]+', m.group(1))}
sizes = {int(l.split('\t')[0], 16): int(l.split('\t')[1]) for l in open(os.path.join(ROOT, 'build/functions.tsv'))}
def body(o):
    out = []
    for i in ppcdis.insns(p, LST, o, sizes[o]):
        out.append(i)
        if i.mnemonic == 'blr' and p.code[i.address + 4:i.address + 8] == b'\0\0\0\0':
            break
    return out
def note(i):
    m = re.search(r'(-?0x[0-9a-f]+|-?\d+)\(r2\)', i.op_str)
    if not m: return ''
    r = p.relocs.get(0x8000 + int(m.group(1), 0))
    if r and r[0] == 'code':
        return '  ; -> code+%#x %s' % (r[1], struct.unpack('>4f', p.code[r[1]:r[1] + 16]))
    return '  ; -> %s' % (r,)
groups = {}
for line in open(os.path.join(ROOT, 'build/survey.tsv')):
    off, ni, name, calls, toc = line.rstrip('\n').split('\t')
    o = int(off, 16)
    mod = re.match(r'\.?([A-Z][A-Z0-9]+)_', name)
    if not mod or mod.group(1) not in sys.argv[1:] or calls or 'data' in toc or 'import' in toc or o in written:
        continue
    ins = body(o)
    key = b''.join(bytes(i.bytes) for i in ins)
    groups.setdefault(key, []).append((o, name, ins))
for key, lst in sorted(groups.items(), key=lambda kv: kv[1][0][1]):
    o, name, ins = lst[0]
    base = re.sub(r'_\d+$', '', name)
    sig = cw_demangle.parse(base)
    print('### ' + ' '.join(f'{x[0]:#x}' for x in lst) + f'  {base}')
    if sig:
        print('    (' + ', '.join(cw_demangle.render(t) for t in sig.params) + ')')
    for i in ins:
        print(f'  {i.address:06x}  {i.mnemonic:8s} {i.op_str}{note(i)}')
