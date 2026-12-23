"""Lecture de la mémoire d'un instantané rppc (pages partagées), sans Unicorn.
EN: Reading of the memory of an rppc snapshot (shared pages), without Unicorn."""
import os, struct, bisect
PAGE = 0x1000
class Mem:
    def __init__(self, d):
        self.dir = d
        self.store = os.path.join(os.path.dirname(d.rstrip('/')), 'pages')
        self.regs = {}
        for line in open(os.path.join(d, 'regs.txt')):
            k, v = line.split()
            self.regs[k] = int(v, 16) if k != 'thread' else int(v)
        self.pages = {}
        binf = os.path.join(d, 'pages.bin')
        if os.path.exists(binf):
            raw = open(binf, 'rb').read()
            for i in range(0, len(raw) - 12, 13):
                a, h, prot = struct.unpack('>IQB', raw[i:i + 13])
                self.pages[a] = f'{h:016x}'
        else:
            for line in open(os.path.join(d, 'pages.txt')):
                a, h, prot = line.split(); self.pages[int(a, 16)] = h
        self.cache = {}
        self.data = self.regs['r2'] - 0x8000
    def page(self, a):
        h = self.pages.get(a)
        if h is None: return None
        if h not in self.cache:
            self.cache[h] = open(os.path.join(self.store, h), 'rb').read()
        return self.cache[h]
    def read(self, a, n):
        out = bytearray()
        while n > 0:
            p = a & ~(PAGE - 1); o = a - p; k = min(n, PAGE - o)
            pg = self.page(p)
            if pg is None: raise KeyError(hex(a))
            out += pg[o:o + k]; a += k; n -= k
        return bytes(out)
    def u32(self, a): return struct.unpack('>I', self.read(a, 4))[0]
    def mapped(self, a): return (a & ~(PAGE - 1)) in self.pages
