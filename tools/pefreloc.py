#!/usr/bin/env python3
"""
pefreloc.py — lit un conteneur PEF : sections (pidata décompressée) et relocations de la section de données.

Module importable :
  pef = Pef(chemin)
  pef.sections[i]   -> dict(kind, data (octets décompressés), size)
  pef.relocs        -> {décalage dans la section de données : ('code'|'data'|'import'|'sec<n>', valeur)}
  pef.cstr_code(off) -> chaîne C lue dans la section de code

En ligne de commande : résumé des relocations.
Format : « Mac OS Runtime Architectures », chapitre 8 (PEF).

EN: pefreloc.py — reads a PEF container: sections (pidata decompressed) and relocations of the data section.

Importable module:
  pef = Pef(path)
  pef.sections[i]   -> dict(kind, data (decompressed bytes), size)
  pef.relocs        -> {offset in the data section: ('code'|'data'|'import'|'sec<n>', value)}
  pef.cstr_code(off) -> C string read in the code section

On the command line: summary of the relocations.
Format: "Mac OS Runtime Architectures", chapter 8 (PEF).
"""
import struct
import sys


def unpack_pidata(src):
    p = 0
    out = bytearray()

    def arg():
        nonlocal p
        v = 0
        while True:
            b = src[p]
            p += 1
            v = (v << 7) | (b & 0x7F)
            if not b & 0x80:
                return v

    while p < len(src):
        b = src[p]
        p += 1
        op, cnt = b >> 5, b & 0x1F
        if cnt == 0:
            cnt = arg()
        if op == 0:
            out += bytes(cnt)
        elif op == 1:
            out += src[p:p + cnt]
            p += cnt
        elif op == 2:
            rc = arg()
            blk = src[p:p + cnt]
            p += cnt
            out += blk * (rc + 1)
        elif op == 3:
            cs, rc = arg(), arg()
            common = src[p:p + cnt]
            p += cnt
            for _ in range(rc):
                out += common
                out += src[p:p + cs]
                p += cs
            out += common
        elif op == 4:
            cs, rc = arg(), arg()
            for _ in range(rc):
                out += bytes(cnt)
                out += src[p:p + cs]
                p += cs
            out += bytes(cnt)
        else:
            raise ValueError(f"opcode pidata {op}")
    return bytes(out)


class Pef:
    def __init__(self, path):
        d = open(path, "rb").read()
        assert d[:8] == b"Joy!peff", "pas un conteneur PEF"
        n = struct.unpack(">H", d[0x20:0x22])[0]
        self.sections = []
        loader = None
        for i in range(n):
            o = 0x28 + 28 * i
            _nm, addr, total, unp, clen, coff, kind = struct.unpack(">iIIIIIB", d[o:o + 25])
            raw = d[coff:coff + clen]
            if kind == 2:
                data = unpack_pidata(raw) + bytes(total - unp)
            elif kind in (0, 1):
                data = raw + bytes(max(0, total - len(raw)))
            else:
                data = raw
            self.sections.append(dict(kind=kind, data=data, size=total, offset=coff))
            if kind == 4:
                loader = raw
        self.code_idx = next(i for i, s in enumerate(self.sections) if s["kind"] == 0)
        self.data_idx = next(i for i, s in enumerate(self.sections) if s["kind"] in (1, 2))
        self.code = self.sections[self.code_idx]["data"]
        self.data = self.sections[self.data_idx]["data"]
        self.relocs = {}
        self._relocate(loader)
        self._exports(loader)

    def _exports(self, L):
        """self.exports : {nom : (section, décalage)}. | EN: self.exports: {name: (section, offset)}."""
        (_ms, _mo, _is, _io, _ts, _to, nlib, nimp, nrel, rel_off, str_off, hash_off, hpow, nexp) = struct.unpack(
            ">14I", L[:56])
        keys = hash_off + 4 * (1 << hpow)
        syms = keys + 4 * nexp
        self.exports = {}
        for k in range(nexp):
            ln = struct.unpack(">I", L[keys + 4 * k:keys + 4 * k + 4])[0] >> 16
            cls_name, value, sec = struct.unpack(">IIh", L[syms + 10 * k:syms + 10 * k + 10])
            no = str_off + (cls_name & 0xFFFFFF)
            self.exports[L[no:no + ln].decode("mac_roman")] = (sec, value)

    def _relocate(self, L):
        (ms, mo, is_, io, _ts, _to, nlib, nimp, nrel, rel_off, str_off, _h, _hp, _ne) = struct.unpack(
            ">14I", L[:56])
        self.main_tv = mo if ms != 0xFFFFFFFF else None   # décalage du vecteur de transition dans la section | EN: offset of the transition vector in the section
        self.init_tv = io if is_ != 0xFFFFFFFF else None
        hdr = 56 + 24 * nlib + 4 * nimp
        self.imports = []
        for k in range(nimp):
            w = struct.unpack(">I", L[56 + 24 * nlib + 4 * k:60 + 24 * nlib + 4 * k])[0]
            no = str_off + (w & 0xFFFFFF)
            self.imports.append(L[no:L.index(b"\0", no)].decode("mac_roman"))
        names = {self.code_idx: "code", self.data_idx: "data"}
        for r in range(nrel):
            sec, _res, count, first = struct.unpack(">HHII", L[hdr + 12 * r:hdr + 12 * r + 12])
            if sec != self.data_idx:
                continue
            ins = [struct.unpack(">H", L[rel_off + first + 2 * k:rel_off + first + 2 * k + 2])[0]
                   for k in range(count)]
            st = dict(addr=0, sc=self.code_idx, sd=self.data_idx, imp=0)

            def put(kind, val=None):
                a = st["addr"]
                if kind == "C":
                    sec_name = names.get(st["sc"], f"sec{st['sc']}")
                elif kind == "D":
                    sec_name = names.get(st["sd"], f"sec{st['sd']}")
                elif kind == "I":
                    sec_name = "import"
                else:
                    sec_name = names.get(kind, f"sec{kind}")
                v = struct.unpack(">I", self.data[a:a + 4])[0]
                self.relocs[a] = (sec_name, val if kind == "I" else v)
                st["addr"] += 4

            def run(i0, i1):
                i = i0
                while i < i1:
                    w = ins[i]
                    if w >> 14 == 0:                         # RelocBySectDWithSkip
                        st["addr"] += 4 * ((w >> 6) & 0xFF)
                        for _ in range(w & 0x3F):
                            put("D")
                    elif w >> 13 == 2:                       # RelocRun
                        sub, n = (w >> 9) & 0xF, (w & 0x1FF) + 1
                        for _ in range(n):
                            if sub == 0:
                                put("C")
                            elif sub == 1:
                                put("D")
                            elif sub == 2:
                                put("C"); put("D"); st["addr"] += 4
                            elif sub == 3:
                                put("C"); put("D")
                            elif sub == 4:
                                put("D"); st["addr"] += 4
                            elif sub == 5:
                                put("I", self.imports[st["imp"]]); st["imp"] += 1
                            else:
                                raise ValueError(f"RelocRun {sub}")
                    elif w >> 13 == 3:                       # RelocSmIndex
                        sub, idx = (w >> 9) & 0xF, w & 0x1FF
                        if sub == 0:
                            put("I", self.imports[idx]); st["imp"] = idx + 1
                        elif sub == 1:
                            st["sc"] = idx
                        elif sub == 2:
                            st["sd"] = idx
                        elif sub == 3:
                            put(idx)
                        else:
                            raise ValueError(f"RelocSmIndex {sub}")
                    elif w >> 12 == 8:                       # RelocIncrPosition
                        st["addr"] += (w & 0xFFF) + 1
                    elif w >> 12 == 9:                       # RelocSmRepeat
                        blk, rep = ((w >> 8) & 0xF) + 1, (w & 0xFF) + 1
                        for _ in range(rep):
                            run(i - blk, i)
                    elif w >> 10 == 0x28:                    # RelocSetPosition
                        i += 1
                        st["addr"] = ((w & 0x3FF) << 16) | ins[i]
                    elif w >> 10 == 0x29:                    # RelocLgByImport
                        i += 1
                        idx = ((w & 0x3FF) << 16) | ins[i]
                        put("I", self.imports[idx]); st["imp"] = idx + 1
                    elif w >> 10 == 0x2C:                    # RelocLgRepeat
                        i += 1
                        blk, rep = ((w >> 6) & 0xF) + 1, ((w & 0x3F) << 16) | ins[i]
                        for _ in range(rep):
                            run(i - 1 - blk, i - 1)
                    elif w >> 10 == 0x2D:                    # RelocLgSetOrBySection
                        i += 1
                        sub, idx = (w >> 6) & 0xF, ((w & 0x3F) << 16) | ins[i]
                        if sub == 0:
                            put(idx)
                        elif sub == 1:
                            st["sc"] = idx
                        elif sub == 2:
                            st["sd"] = idx
                        else:
                            raise ValueError(f"RelocLgSetOrBySection {sub}")
                    else:
                        raise ValueError(f"relocation inconnue {w:04x} à l'instruction {i}")
                    i += 1

            run(0, len(ins))

    def cstr_code(self, off):
        e = self.code.index(b"\0", off)
        return self.code[off:e].decode("mac_roman")

    def word(self, off):
        return struct.unpack(">I", self.data[off:off + 4])[0]


if __name__ == "__main__":
    pef = Pef(sys.argv[1])
    from collections import Counter
    print("sections :", [(s["kind"], s["size"]) for s in pef.sections])
    print("relocations de la section de données :", len(pef.relocs),
          Counter(k for k, _ in pef.relocs.values()))
