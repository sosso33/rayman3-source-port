#!/usr/bin/env python3
"""disas.py MOTIF [...] : désassemble (llvm-mc) les fonctions du fragment Mac principal dont le nom contient
MOTIF ; annote les chargements par le TOC (r2) avec la cible relogée et, pour les constantes, leur valeur.

EN: disas.py PATTERN [...]: disassembles (llvm-mc) the functions of the main Mac fragment whose name contains
PATTERN; annotates loads through the TOC (r2) with the relocated target and, for constants, their value."""
import os, re, struct, sys
sys.path.insert(0, os.path.dirname(__file__))
import ppcdis
from pefreloc import Pef
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
p = Pef(os.path.join(HERE, '../../mac/fragments/00_Rayman_3.pef'))
TOC = 0x8000
LST = ppcdis.code_listing(p, os.path.join(ROOT, 'build/code.dis.pkl'))
funcs = [l.rstrip('\n').split('\t') for l in open(os.path.join(HERE, '../build/functions.tsv'))]
def toc_note(disp):
    o = TOC + disp
    r = p.relocs.get(o)
    if not r: return f'toc[{o:#x}]=?'
    if r[0] == 'code':
        fl = struct.unpack('>4f', p.code[r[1]:r[1] + 16])
        return f'code+{r[1]:#x} {fl}'
    if r[0] == 'import': return f'import {r[1]}'
    return f'données+{r[1]:#x}'
for pat in sys.argv[1:]:
    for off, size, name, _ in funcs:
        if pat not in name: continue
        o, n = int(off, 16), int(size)
        print(f'### {name} @ {o:#x}')
        for i in ppcdis.insns(p, LST, o, n):
            note = ''
            m = re.search(r'(-?0x[0-9a-f]+|-?\d+)\(r2\)', i.op_str)
            if m: note = '  ; ' + toc_note(int(m.group(1), 0))
            print(f'  {i.address:06x}  {i.mnemonic:8s} {i.op_str}{note}')
            if i.mnemonic == 'blr' and p.code[i.address + 4:i.address + 8] == b'\0\0\0\0': break
