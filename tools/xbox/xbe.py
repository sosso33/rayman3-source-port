#!/usr/bin/env python3
"""xbe.py — lecture d'un exécutable Xbox (XBE) pour l'étude du rendu de la version Xbox de 2003 (lecture seule).

    xbe.py XBE sections                 en-tête et sections
    xbe.py XBE strings [MIN]            chaînes ASCII avec leur adresse virtuelle
    xbe.py XBE xrefs ADRESSE…           instructions qui citent ces adresses (immédiats, déplacements)
    xbe.py XBE dis ADRESSE [N]          désassemble N instructions (x86 32 bits, capstone)
    xbe.py XBE func ADRESSE             désassemble une fonction jusqu'au premier ret hors des sauts internes

Rien de l'exécutable n'est écrit dans le dépôt : les sorties vont où l'on veut (hors dépôt).

EN: xbe.py — reading of an Xbox executable (XBE) for the study of the rendering of the 2003 Xbox version
(read-only).

    xbe.py XBE sections                 header and sections
    xbe.py XBE strings [MIN]            ASCII strings with their virtual address
    xbe.py XBE xrefs ADDRESS…           instructions that cite these addresses (immediates, displacements)
    xbe.py XBE dis ADDRESS [N]          disassembles N instructions (32-bit x86, capstone)
    xbe.py XBE func ADDRESS             disassembles a function up to the first ret outside internal jumps

Nothing from the executable is written into the repo: the outputs go wherever wanted (outside the repo).
"""
import struct
import sys

import capstone


class Xbe:
    def __init__(self, path):
        self.data = open(path, 'rb').read()
        d = self.data
        if d[:4] != b'XBEH':
            raise SystemExit('pas un XBE')
        self.base, = struct.unpack_from('<I', d, 0x104)
        nsec, secaddr = struct.unpack_from('<II', d, 0x11C)
        self.entry_raw, = struct.unpack_from('<I', d, 0x128)
        self.sections = []
        for i in range(nsec):
            off = secaddr - self.base + i * 0x38
            flags, va, vsz, raw, rsz, nameaddr = struct.unpack_from('<IIIIII', d, off)
            name = d[nameaddr - self.base:].split(b'\0', 1)[0].decode('latin-1')
            self.sections.append((name, va, vsz, raw, rsz, flags))
        # adresse d'entrée chiffrée (XOR débogage ou détail) : on tente les deux clés connues
        # EN: encrypted entry address (XOR debug or retail): both known keys are tried
        self.entry = None
        for key in (0xA8FC57AB, 0x94859D4B):
            e = self.entry_raw ^ key
            if self.section_of(e):
                self.entry = e
                break

    def section_of(self, va):
        for s in self.sections:
            if s[1] <= va < s[1] + s[2]:
                return s
        return None

    def read(self, va, n):
        s = self.section_of(va)
        if s is None:
            return None
        off = va - s[1]
        if off >= s[4]:
            return bytes(n)
        return self.data[s[3] + off: s[3] + min(off + n, s[4])]

    def u32(self, va):
        b = self.read(va, 4)
        return struct.unpack('<I', b)[0] if b and len(b) == 4 else None

    def cstr(self, va, n=256):
        b = self.read(va, n) or b''
        return b.split(b'\0', 1)[0].decode('latin-1')


def md():
    m = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    m.detail = True
    return m


def text_sections(x):
    return [s for s in x.sections if s[5] & 4 or s[0] in ('.text', 'D3D', 'XGRPH', 'DSOUND', 'XPP', 'D3DX', 'XNET')]


def cmd_sections(x, args):
    print('base %08x entrée %s' % (x.base, '%08x' % x.entry if x.entry else '?'))
    for n, va, vsz, raw, rsz, fl in x.sections:
        print('%-10s va %08x-%08x fichier %08x taille %08x drapeaux %x' % (n, va, va + vsz, raw, rsz, fl))


def cmd_strings(x, args):
    mn = int(args[0]) if args else 6
    for n, va, vsz, raw, rsz, fl in x.sections:
        b = x.data[raw:raw + rsz]
        i = 0
        while i < len(b):
            j = i
            while j < len(b) and 32 <= b[j] < 127:
                j += 1
            if j - i >= mn and j < len(b) and b[j] == 0:
                print('%08x %-8s %s' % (va + i, n, b[i:j].decode()))
            i = j + 1


def cmd_xrefs(x, args):
    targets = {int(a, 16) for a in args}
    m = md()
    for s in x.sections:
        if not (s[5] & 4):
            continue
        n, va, vsz, raw, rsz, fl = s
        code = x.data[raw:raw + rsz]
        # balayage linéaire ; resynchronisation octet par octet si capstone échoue
        # EN: linear sweep; byte-by-byte resynchronization if capstone fails
        off = 0
        while off < len(code):
            got = False
            for ins in m.disasm(code[off:], va + off):
                got = True
                off = ins.address - va + ins.size
                for op in ins.operands:
                    v = None
                    if op.type == capstone.x86.X86_OP_IMM:
                        v = op.imm & 0xffffffff
                    elif op.type == capstone.x86.X86_OP_MEM:
                        v = op.mem.disp & 0xffffffff
                    if v in targets:
                        print('%08x %-10s %s %s  -> %08x' % (ins.address, n, ins.mnemonic, ins.op_str, v))
            if not got:
                off += 1


def cmd_dis(x, args):
    va = int(args[0], 16)
    cnt = int(args[1]) if len(args) > 1 else 60
    m = md()
    code = x.read(va, cnt * 16)
    for i, ins in enumerate(m.disasm(code, va)):
        if i >= cnt:
            break
        print('%08x  %-7s %s' % (ins.address, ins.mnemonic, ins.op_str))


def cmd_func(x, args):
    va = int(args[0], 16)
    m = md()
    code = x.read(va, 0x4000)
    maxjmp = va
    for ins in m.disasm(code, va):
        print('%08x  %-7s %s' % (ins.address, ins.mnemonic, ins.op_str))
        if ins.mnemonic.startswith('j') and ins.operands and ins.operands[0].type == capstone.x86.X86_OP_IMM:
            maxjmp = max(maxjmp, ins.operands[0].imm)
        if ins.mnemonic in ('ret', 'retn') and ins.address >= maxjmp:
            break


if __name__ == '__main__':
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    x = Xbe(sys.argv[1])
    {'sections': cmd_sections, 'strings': cmd_strings, 'xrefs': cmd_xrefs, 'dis': cmd_dis,
     'func': cmd_func}[sys.argv[2]](x, sys.argv[3:])
