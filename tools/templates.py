#!/usr/bin/env python3
"""
templates.py — décode les templates de byte-swap du portage Mac (Rayman3ByteSwap.cpp) et en tire les
structures du moteur (noms, types, tailles, décalages).

  templates.py FRAGMENT.pef [--json SORTIE.json] [--header SORTIE.h]

Les références entre templates sont posées à l'exécution par l'initialiseur statique
(__sinit__Rayman3ByteSwap_cpp) : on l'exécute dans Unicorn (pefemu.py) avant de lire la table.

Format (lu dans CByteSwap::ApplyTemplate, ZonicLib, code 0x94130 ; table des types en données 0x18a18) :
  flux de mots big-endian ;  op = mot suivant
  0               fin du template
  1, nom          kTemplateName (début)
  2, nom, type…   le champ suivant porte un nom
  type            champ anonyme
  Chaque type a (taille de l'élément, nombre fixe = 1 ?, à retourner ?) ; si le nombre n'est pas fixe, un
  compteur suit le type :  n >= 0 | -1/-2, décalage, taille (1/2/4), -4 si signé | -3, clé (variable stockée).
  Puis, selon le type : 0x1e/0x20 (structure incluse / tableau de structures) et 0x1f/0x21 (pointeur vers
  structure / vers tableau) : 1 mot, le template visé ; 0x22 : 1 mot ; 0x23/0x24 : 1 mot (taille 4 imposée) ;
  0x2d/0x2e kCallback : 1 mot ; 0x2f « Storing Value » : 1 mot (nom de variable) ; 0x31 UserBreak : 1 mot ;
  0x2b kIfElse : expression (compteur), nombre de mots si vrai (compteur), si faux (compteur).

EN: templates.py — decodes the byte-swap templates of the Mac port (Rayman3ByteSwap.cpp) and derives the engine
structures from them (names, types, sizes, offsets).

  templates.py FRAGMENT.pef [--json OUTPUT.json] [--header OUTPUT.h]

The references between templates are set at run time by the static initializer
(__sinit__Rayman3ByteSwap_cpp): it is run in Unicorn (pefemu.py) before reading the table.

Format (read in CByteSwap::ApplyTemplate, ZonicLib, code 0x94130; table of types at data 0x18a18):
  stream of big-endian words;  op = next word
  0               end of the template
  1, name         kTemplateName (start)
  2, name, type…  the following field has a name
  type            anonymous field
  Each type has (element size, fixed number = 1?, to swap?); if the number is not fixed, a counter follows the
  type:  n >= 0 | -1/-2, offset, size (1/2/4), -4 if signed | -3, key (stored variable).
  Then, depending on the type: 0x1e/0x20 (included structure / array of structures) and 0x1f/0x21 (pointer to
  structure / to array): 1 word, the targeted template; 0x22: 1 word; 0x23/0x24: 1 word (size 4 imposed);
  0x2d/0x2e kCallback: 1 word; 0x2f "Storing Value": 1 word (variable name); 0x31 UserBreak: 1 word;
  0x2b kIfElse: expression (counter), number of words if true (counter), if false (counter).
"""
import json
import struct
import sys

from pefemu import PefEmu

SINIT_SIG = struct.pack(">6I", 0x7C0802A6, 0xBDA1FFB4, 0x38800000, 0x38A00000, 0x38C07FFF, 0x38E07FFF)
TABLE_START = 0x133D0

# type : (nom C, taille, nombre fixe à 1, retourné)   — table de ZonicLib, noms d'après l'usage
# EN: type: (C name, size, fixed number at 1, swapped)   — ZonicLib table, names from usage
TYPES = {
    0x03: ("ubiU8", 1, 1, 0), 0x04: ("ubiS16", 2, 1, 1), 0x05: ("ubiS32", 4, 1, 1), 0x06: ("ubiS64", 8, 1, 1),
    0x07: ("char", 1, 1, 0), 0x08: ("ubiU16", 2, 1, 1), 0x09: ("ubiU32", 4, 1, 1), 0x0A: ("ubiU64", 8, 1, 1),
    0x0B: ("float", 4, 1, 1), 0x0C: ("double", 8, 1, 1),
    0x0D: ("char /*chaîne*/", 0, 0, 0), 0x0E: ("char* /*chaîne*/", 0, 1, 0), 0x0F: ("wchar_t /*chaîne*/", 0, 0, 0),
    0x10: ("?10", 0, 1, 0),
    0x11: ("ubiU8", 1, 0, 0), 0x12: ("ubiU16", 2, 0, 1), 0x13: ("ubiU32", 4, 0, 1), 0x14: ("ubiU64", 8, 0, 1),
    0x15: ("ubiU8 /*triplet*/", 3, 0, 1),
    0x16: ("ubiU8", 1, 1, 0), 0x17: ("ubiU16 /*non retourné*/", 2, 1, 0), 0x18: ("void*", 4, 1, 0),
    0x19: ("ubiU64 /*non retourné*/", 8, 1, 0),
    0x1A: ("ubiU8", 1, 0, 0), 0x1B: ("ubiU16 /*non retourné*/", 2, 0, 0), 0x1C: ("void*", 4, 0, 0),
    0x1D: ("ubiU64 /*non retourné*/", 8, 0, 0),
    0x1E: ("struct", 0, 1, 1), 0x1F: ("struct*", 4, 1, 0), 0x20: ("struct", 0, 0, 1), 0x21: ("struct* /*tableau*/", 4, 0, 0),
    0x22: ("?22", 4, 0, 0), 0x23: ("ubiU32 /*23*/", 4, 1, 1), 0x24: ("ubiU32 /*24*/", 4, 1, 0), 0x25: ("?25", 0, 0, 1),
    0x26: ("?26", 0, 0, 0), 0x27: ("ubiU16 /*27*/", 2, 1, 0), 0x28: ("ubiU32 /*28*/", 4, 1, 0),
    0x29: ("ubiU64 /*29*/", 8, 1, 0), 0x2A: ("?2a", 0, 0, 0), 0x2B: ("kIfElse", 0, 0, 0), 0x2C: ("kCase", 0, 0, 0),
    0x2D: ("kCallback", 0, 1, 0), 0x2E: ("kCallback", 0, 0, 0), 0x2F: ("kStoreValue", 0, 0, 0),
    0x30: ("?30", 0, 0, 0), 0x31: ("kUserBreak", 0, 1, 0),
}
REF_TYPES = (0x1E, 0x1F, 0x20, 0x21)
ONE_WORD = (0x22, 0x23, 0x24, 0x2D, 0x2E, 0x2F, 0x31)


class Decoder:
    def __init__(self, path):
        self.e = e = PefEmu(path)
        o = e.pef.code.find(SINIT_SIG)
        assert o >= 0, "initialiseur introuvable"
        e.call_code(o)
        self.mem = e.read_data(0, len(e.pef.data))
        self.relocs = e.pef.relocs

    def w(self, off):
        return struct.unpack(">I", self.mem[off:off + 4])[0]

    def s(self, off):
        return struct.unpack(">i", self.mem[off:off + 4])[0]

    def name_at(self, off):
        r = self.relocs.get(off)
        if not r or r[0] != "code":
            return None
        try:
            return self.e.pef.cstr_code(r[1])
        except ValueError:
            return None

    def ref(self, off):
        return self.e.data_off(self.w(off))

    def count(self, p):
        """Compteur à p -> (description, nombre constant ou None, p suivant).
        EN: Counter at p -> (description, constant number or None, next p)."""
        n = self.s(p)
        if n in (-1, -2):
            off, size, sgn = self.s(p + 4), self.s(p + 8), self.s(p + 12)
            base = "structure" if n == -1 else "parent"
            return (dict(field_offset=off, size=size, signed=sgn == -4, base=base), None, p + 16)
        if n == -3:
            return (dict(variable=self.name_at(p + 4) or self.w(p + 4)), None, p + 8)
        return (n, n, p + 4)


def parse_template(dec, o):
    """Template commençant à o (mot 1) -> dict ; s'arrête au 0 de fin.
    EN: Template starting at o (word 1) -> dict; stops at the final 0."""
    st = dict(name=dec.name_at(o + 4), offset=o, fields=[])
    p = o + 8
    while True:
        op = dec.w(p)
        if op == 0:
            st["end"] = p
            return st, p + 4
        fname = None
        if op == 2:
            fname = dec.name_at(p + 4)
            p += 8
            op = dec.w(p)
        if op == 1:                       # template imbriqué sans fin : ne devrait pas arriver | EN: nested template without an end: should not happen
            raise ValueError(f"début de template à {p:#x} dans {st['name']}")
        if op not in TYPES:
            raise ValueError(f"type inconnu {op:#x} à {p:#x} dans {st['name']}")
        p += 4
        f = dict(name=fname, type=op)
        _cname, _size, fixed, _swap = TYPES[op]
        if op == 0x2B:
            f["expr"], _, p = dec.count(p)
            f["true_words"], _, p = dec.count(p)
            f["false_words"], _, p = dec.count(p)
        elif not fixed:
            f["count"], _, p = dec.count(p)
        if op in REF_TYPES:
            r = dec.ref(p)
            f["ref"] = r
            p += 4
        elif op in ONE_WORD:
            f["arg"] = dec.name_at(p) or dec.s(p)
            p += 4
        st["fields"].append(f)


def decode(path):
    dec = Decoder(path)
    structs = []
    o = TABLE_START
    end = len(dec.mem)
    while o < end:
        w = dec.w(o)
        if w == 1 and dec.name_at(o + 4):
            st, o = parse_template(dec, o)
            structs.append(st)
            continue
        if w == 0 or dec.ref(o) is not None:   # bourrage ou variable « X_ByteSwap » pointant un template | EN: padding or "X_ByteSwap" variable pointing to a template
            o += 4
            continue
        break
    by_off = {s["offset"]: s for s in structs}
    for s in structs:
        for f in s["fields"]:
            if "ref" in f:
                t = by_off.get(f["ref"])
                f["ref"] = t["name"] if t else (f"@{f['ref']:#x}" if f["ref"] is not None else None)
    layout(structs)
    return structs, o


def layout(structs, max_align=4):
    """Taille et décalages, alignement naturel plafonné à max_align (TODO(vérifier) : SetDefaultAlignment).
    EN: Size and offsets, natural alignment capped at max_align (TODO(verify): SetDefaultAlignment)."""
    by_name = {s["name"]: s for s in structs}

    def size_align(f):
        t = f["type"]
        n = f.get("count", 1) if isinstance(f.get("count", 1), int) else 1
        if t in (0x1E, 0x20):
            sub = by_name.get(f["ref"])
            if sub is None or sub.get("size") is None:
                return None, None
            return sub["size"] * n, sub["align"]
        es = TYPES[t][1]
        if es == 0:
            return 0, 1
        return es * n, min(es if es != 3 else 1, max_align)

    for _ in range(len(structs)):
        changed = False
        for s in structs:
            if s.get("size") is not None:
                continue
            off, al, ok = 0, 1, True
            for f in s["fields"]:
                sz, a = size_align(f)
                if sz is None:
                    ok = False
                    break
                off = (off + a - 1) // a * a
                f["offset"] = off
                off += sz
                al = max(al, a)
            if ok:
                s["size"] = (off + al - 1) // al * al
                s["align"] = al
                changed = True
        if not changed:
            break


def c_header(structs):
    out = ["/* Généré par tools/templates.py depuis les templates de byte-swap du portage Mac (1.0.2).",
           " * Décalages calculés (alignement naturel plafonné à 4) : à vérifier contre le code. */", ""]
    for s in structs:
        out.append(f"/* template @{s['offset']:#x}, taille {s.get('size', '?')} */")
        out.append(f"typedef struct {s['name']} {{")
        for i, f in enumerate(s["fields"]):
            t = f["type"]
            cname = TYPES[t][0]
            if t in (0x1E, 0x20):
                cname = f["ref"] or "void"
            elif t in (0x1F, 0x21):
                cname = (f["ref"] or "void") + "*"
            name = f["name"] or f"anon{i}"
            cnt = f.get("count")
            dim = f"[{cnt}]" if isinstance(cnt, int) and t not in (0x21,) and cnt != 1 else ""
            note = f" /* nombre : {json.dumps(cnt, ensure_ascii=False)} */" if isinstance(cnt, dict) else ""
            if t >= 0x2B:
                out.append(f"    /* {cname} {f.get('arg', '')} */")
                continue
            off = f.get("offset")
            out.append(f"    {cname} {name}{dim};{note}" + (f" /* +{off:#x} */" if off is not None else ""))
        out.append(f"}} {s['name']};")
        out.append("")
    return "\n".join(out)


if __name__ == "__main__":
    structs, stop = decode(sys.argv[1])
    if "--json" in sys.argv:
        json.dump(structs, open(sys.argv[sys.argv.index("--json") + 1], "w"), indent=1, ensure_ascii=False)
    if "--header" in sys.argv:
        open(sys.argv[sys.argv.index("--header") + 1], "w").write(c_header(structs))
    from collections import Counter
    print(len(structs), "structures,", sum(len(s["fields"]) for s in structs), "champs ; arrêt à", hex(stop))
    print("types :", sorted(Counter(hex(f["type"]) for s in structs for f in s["fields"]).items()))
    print("sans taille :", sum(1 for s in structs if s.get("size") is None))
