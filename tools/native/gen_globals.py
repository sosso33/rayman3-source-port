#!/usr/bin/env python3
"""
gen_globals.py [--apply SRC] [--report] : définitions natives des variables globales de l'original.

Dans le code de référence, les globales sont seulement déclarées (`extern`) : au banc, chacune est reliée à son
adresse dans la section de données du fragment Mac (src/*/globals.tsv). Le portage natif doit les définir, avec leur
valeur initiale. Pour chaque globale non définie de l'édition de liens native (build/native_inventory.tsv,
tools/native/build.sh) :
  - fichier hôte : un .c qui la déclare (le type y est connu) ;
  - type : lu par clang (disposition i386 = disposition de l'original, `-fdump-record-layouts-canonical` sur une
    structure sonde `__typeof__(globale)`), champ par champ ;
  - valeur : octets de la section de données (gros-boutiste) décodés selon le type, champ par champ : l'initialiseur
    C est donc juste aussi en 64 bits ;
  - pointeurs relogés : vers le code → la fonction C de même décalage (alias d'assembleur, pas de conflit de
    prototype) ; vers les données → la globale qui contient la cible (+ décalage), ou une chaîne littérale ; sinon
    NULL avec un commentaire.
Les définitions vont en fin de fichier hôte, dans un bloc `#ifdef R3_NATIVE` (invisible au banc, qui relie les
globales aux données de l'original). Sans --apply : écrit build/native_globals/<fichier>.inc et le bilan.

EN: gen_globals.py [--apply SRC] [--report]: native definitions of the global variables of the original.

In the reference code, globals are only declared (`extern`): on the bench, each is linked to its address in
the data section of the Mac fragment (src/*/globals.tsv). The native port must define them, with their initial
value. For each undefined global of the native link (build/native_inventory.tsv, tools/native/build.sh):
  - host file: a .c that declares it (the type is known there);
  - type: read by clang (i386 layout = layout of the original, `-fdump-record-layouts-canonical` on a probe
    structure `__typeof__(global)`), field by field;
  - value: bytes of the data section (big-endian) decoded according to the type, field by field: the C
    initializer is therefore correct in 64 bits too;
  - relocated pointers: to code → the C function at the same offset (assembler alias, no prototype
    conflict); to data → the global containing the target (+ offset), or a string literal; otherwise NULL
    with a comment.
The definitions go at the end of the host file, in an `#ifdef R3_NATIVE` block (invisible to the bench, which
links the globals to the data of the original). Without --apply: writes build/native_globals/<fichier>.inc
and the report.
"""
import argparse
import collections
import glob
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.dirname(HERE))
import difftest as dt  # noqa: E402
from pefreloc import Pef  # noqa: E402

CLANG = "/opt/homebrew/opt/llvm/bin/clang"
BEGIN, END = "#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */", "#endif /* R3_NATIVE */"
SCALARS = {"char": (1, "u"), "unsigned char": (1, "u"), "signed char": (1, "s"), "_Bool": (1, "u"),
           "unsigned short": (2, "u"), "short": (2, "s"), "unsigned int": (4, "u"), "int": (4, "s"),
           "unsigned long": (4, "u"), "long": (4, "s"), "unsigned long long": (8, "u"), "long long": (8, "s"),
           "float": (4, "f"), "double": (8, "d")}


class Ctx:
    def __init__(self, src):
        self.src = src
        self.pef = Pef(dt.FRAGMENT)
        self.data = self.pef.data
        self.relocs = self.pef.relocs
        import icall
        # vecteur de transition (données) -> fonction (code) : sous CFM, un pointeur de fonction désigne le vecteur
        # EN: transition vector (data) -> function (code): under CFM, a function pointer designates the vector
        self.tv_code = {tv: code for code, tv in icall.original_tvs(self.pef).items()}
        self.globs = {}                       # nom -> (décalage, taille) | EN: name -> (offset, size)
        for f in glob.glob(os.path.join(src, "*", "*.tsv")):
            for line in open(f):
                p = line.rstrip("\n").split("\t")
                if len(p) >= 3 and not p[0].startswith("#") and p[1].startswith("0x"):
                    try:
                        self.globs.setdefault(p[0], (int(p[1], 16), int(p[2], 0)))
                    except ValueError:
                        self.globs.setdefault(p[0], (int(p[1], 16), 0))
        self.by_off = sorted((o, s, n) for n, (o, s) in self.globs.items())
        self.funcs = {}                       # décalage de code -> nom de base | EN: code offset -> base name
        for line in open(os.path.join(ROOT, "build/functions.tsv")):
            p = line.split("\t")
            self.funcs.setdefault(int(p[0], 16), dt.base_name(p[2]))
        self.defined_c = set()                # fonctions définies dans src/ | EN: functions defined in src/
        for f in glob.glob(os.path.join(src, "*", "*.c")):
            for m in re.finditer(r"^[A-Za-z_][\w \*]*?\b(\w+)\s*\([^;]*?\)\s*\{", open(f).read(), re.M):
                self.defined_c.add(m.group(1))
        # décalage de code -> fonction écrite de même code (décalages du commentaire d'en-tête, comme
        # tools/native/gen_aliases.py : « /* 0x1752d0 0x175360 0x1753f0 — … */ »)
        # EN: code offset -> written function with the same code (offsets of the header comment, like
        # tools/native/gen_aliases.py: "/* 0x1752d0 0x175360 0x1753f0 — … */")
        self.same_code = {}
        pat = re.compile(r"/\*\s*((?:0x[0-9a-f]+(?:[ ,]|\n\s*\*\s*)*)+)[^*]*(?:\*(?!/)[^*]*)*\*/\s*\n"
                         r"(?:static\s+)?[A-Za-z_][\w \*]*?\b([A-Za-z_]\w*)\s*\([^;{]*\)\s*\{", re.S)
        for f in glob.glob(os.path.join(src, "*", "*.c")):
            for m in pat.finditer(open(f).read()):
                if m.group(2) in self.defined_c:
                    for x in re.findall(r"0x[0-9a-f]+", m.group(1)):
                        self.same_code.setdefault(int(x, 16), m.group(2))
        self.aliases = {}                     # nom C -> nom d'alias déclaré dans le bloc | EN: C name -> alias name declared in the block
        self.anon = {}                        # tableaux anonymes du bloc : nom -> définition | EN: anonymous arrays of the block: name -> definition
        self.problems = None

    def alias(self, sym):
        a = "r3n_" + sym
        self.aliases[a] = sym
        return a

    def global_at(self, off):
        import bisect
        i = bisect.bisect_right(self.by_off, (off, 1 << 40, "")) - 1
        if i >= 0:
            o, s, n = self.by_off[i]
            if o <= off < o + max(s, 1):
                return n, off - o
        return None

    def cstring_at(self, off):
        end = self.data.find(b"\0", off)
        if end < 0 or end - off > 512:
            return None
        s = self.data[off:end]
        if all(32 <= c < 127 or c in (9, 10, 13) or c >= 0xA0 for c in s):
            return s.decode("mac_roman")
        return None

    def anon_array(self, target, pointee):
        """Données sans nom désignées par un pointeur (ex. gabarits d'en-têtes de fichiers) : tableau statique du
        type pointé, jusqu'à la globale ou au mot relogé suivant (64 éléments au plus).

        EN: Unnamed data designated by a pointer (e.g. file header templates): static array of the pointed type, up to
        the global or the next relocated word (64 elements at most)."""
        base = pointee.replace("const ", "").strip()
        if base not in SCALARS:
            return None
        sz, _ = SCALARS[base]
        import bisect
        i = bisect.bisect_right(self.by_off, (target, 1 << 40, ""))
        end = self.by_off[i][0] if i < len(self.by_off) else target + 64 * sz
        end = min(end, target + 64 * sz)
        for a in range(target, end, 4):
            if a in self.relocs and a != target:
                end = a
                break
        n = max(1, (end - target) // sz)
        name = f"r3d_{target:x}"
        vals = []
        for k in range(n):
            b = self.data[target + k * sz:target + (k + 1) * sz]
            if base == "float":
                vals.append(float.hex(struct.unpack(">f", b)[0]) + "f")
            elif base == "double":
                vals.append(float.hex(struct.unpack(">d", b)[0]))
            else:
                vals.append(str(int.from_bytes(b, "big", signed=SCALARS[base][1] == "s")))
        self.anon[name] = (f"static {pointee} {name}[{n}] = {{{', '.join(vals)}}};   "
                           f"/* données+{target:#x}, sans nom (taille supposée) */")
        return name

    def code_string(self, target):
        """Chaîne constante de la section de code (tables de chaînes de CodeWarrior) : littéral C, ou None.
        EN: Constant string of the code section (CodeWarrior string tables): C literal, or None."""
        code = self.pef.code
        if target <= 0 or target >= len(code):
            return None
        end = code.find(b"\0", target)
        if end < 0 or end - target > 512:
            return None
        b = code[target:end]
        if not all(32 <= c < 127 or c in (9, 10, 13) for c in b):
            return None
        return '"' + "".join(f"\\x{c:02x}" if c < 32 or c in (34, 92) or c > 126 else chr(c) for c in b) + '"'

    def pointer(self, off, ty="void *"):
        """Expression C d'un mot de 32 bits relogé (ou non) à off dans les données ; ty : type C du champ.
        EN: C expression of a relocated (or not) 32-bit word at off in the data; ty: C type of the field."""
        word = struct.unpack(">I", self.data[off:off + 4])[0]
        r = self.relocs.get(off)
        if r is None:
            return "0" if word == 0 else f"(void *){word:#x}u /* mot non relogé */"
        kind, target = r[0], (r[1] if isinstance(r[1], int) else word)
        if kind == "data" and target in self.tv_code:
            kind, target = "code", self.tv_code[target]
        elif kind == "data" and self.relocs.get(target, ("",))[0] == "code" \
                and self.relocs.get(target + 4) == ("data", 0x8000):
            kind, target = "code", self.relocs[target][1]
        if kind == "code":
            name = self.funcs.get(target)
            if name and name in self.defined_c:
                return f"(void *){self.alias(name)}"
            if target in self.same_code:
                same = self.same_code[target]
                return f"(void *){self.alias(same)} /* {name or '?'} : même code */"
            if not name:
                lit = self.code_string(target)
                if lit is not None:
                    return f"(void *){lit} /* chaîne de la section de code, code+{target:#x} */"
            return f"0 /* code+{target:#x} {name or '?'} : pas en C */"
        if kind == "data":
            g = self.global_at(target)
            if g:
                n, k = g
                return f"(void *)({self.alias(n)} + {k})" if k else f"(void *){self.alias(n)}"
            pointee = ty.rsplit("*", 1)[0].strip() if "*" in ty and "(" not in ty else ""
            if pointee.replace("const ", "").strip() in ("char", "unsigned char", "signed char"):
                s = self.cstring_at(target)
                if s is not None:
                    return '"' + s.encode("unicode_escape").decode("ascii").replace('"', '\\"') + '"'
            a = self.anon_array(target, pointee) if pointee else None
            if a:
                return a
            if self.problems is not None:
                self.problems.append(f"pointeur vers données+{target:#x} sans nom (type {ty}) : NULL")
            return f"0 /* données+{target:#x} : cible sans nom */"
        if kind == "import" and isinstance(r[1], str):
            # donnée ou fonction d'une bibliothèque du portage Mac lue par son entrée du TOC (_ftype,
            # EN: data or function of a library of the Mac port read through its TOC entry (_ftype,
            # CString::smDefaultTextEncoding, destructeurs importés…) : fournie en natif par port/ sous le nom
            # R3_IMP_<nom de l'import> (port/imports_data.c)
            # EN: R3_IMP_<import name> (port/imports_data.c)
            return f"(void *){self.alias('R3_IMP_' + re.sub(r'[^A-Za-z0-9_]', '_', r[1]))}"
        return f"0 /* import {r} */"


# --- disposition des types (clang) -------------------------------------------------------------------------------
# EN: --- type layout (clang) -----------------------------------------------------------------------------------------

def parse_layouts(text):
    """Records : nom -> (taille, [(profondeur, décalage, type, nom)]).
    EN: Records: name -> (size, [(depth, offset, type, name)])."""
    recs = {}
    for block in text.split("*** Dumping AST Record Layout")[1:]:
        lines = [l for l in block.splitlines() if "|" in l]
        if not lines:
            continue
        head = lines[0].split("|", 1)[1].strip()
        m = re.search(r"\[sizeof=(\d+)", block)
        size = int(m.group(1)) if m else 0
        fields = []
        for l in lines[1:]:
            left, right = l.split("|", 1)
            if not left.strip() or right.strip().startswith("[sizeof"):
                continue
            depth = (len(right) - len(right.lstrip(" "))) // 2
            off = left.strip()
            if ":" in off:
                fields.append((depth, None, right.strip(), ""))      # champ de bits | EN: bit field
                continue
            body = right.strip()
            mm = re.match(r"(.*?)\s*(\w+)$", body)
            fields.append((depth, int(off), mm.group(1) if mm else body, mm.group(2) if mm else ""))
        recs.setdefault(head, (size, fields))
    return recs


class Typer:
    def __init__(self, recs):
        self.recs = recs

    def size(self, ty):
        ty = ty.strip()
        m = re.match(r"(.*?)\[(\d+)\]$", ty)
        if m:
            return int(m.group(2)) * self.size(m.group(1))
        if "*" in ty or "(" in ty:
            return 4
        if ty.startswith("enum "):
            return 4
        t = ty.replace("const ", "").replace("volatile ", "").strip()
        if t in SCALARS:
            return SCALARS[t][0]
        if t in self.recs:
            return self.recs[t][0]
        raise KeyError(ty)


def split_array(ty):
    """« T[3][4] » -> (« T[4] », 3) ; sinon None. | EN: "T[3][4]" -> ("T[4]", 3); otherwise None."""
    m = re.match(r"(.*?)\[(\d+)\]((?:\[\d+\])*)$", ty.strip())
    if not m:
        return None
    return m.group(1) + m.group(3), int(m.group(2))


def init_of(ctx, typer, ty, off, problems):
    ty = ty.strip()
    arr = split_array(ty)
    if arr:
        elem, n = arr
        es = typer.size(elem)
        base = elem.replace("const ", "").strip()
        if base in ("char", "unsigned char", "signed char") and n > 1:
            b = ctx.data[off:off + n]
            if not any(b):
                return "{0}"
            return "{" + ", ".join(str(x) for x in b) + "}"
        vals = [init_of(ctx, typer, elem, off + i * es, problems) for i in range(n)]
        while vals and vals[-1] in ("0", "{0}"):
            vals.pop()
        return "{" + ", ".join(vals) + "}" if vals else "{0}"
    if "*" in ty or "(" in ty:
        return ctx.pointer(off, ty)
    t = ty.replace("const ", "").replace("volatile ", "").strip()
    if t.startswith("enum "):
        return str(struct.unpack(">i", ctx.data[off:off + 4])[0])
    if t in SCALARS:
        sz, k = SCALARS[t]
        b = ctx.data[off:off + sz]
        if off in ctx.relocs:
            problems.append(f"pointeur relogé à données+{off:#x} dans un champ « {t} » : vue C à revoir")
            return "0"
        if k == "f":
            v = struct.unpack(">f", b)[0]
            return "0" if v == 0 and b == b"\0" * 4 else (float.hex(v) + "f" if v == v and abs(v) != float("inf")
                                                          else f"__builtin_bit_cast(float, {int.from_bytes(b, 'big'):#x}u)")
        if k == "d":
            v = struct.unpack(">d", b)[0]
            return "0" if b == b"\0" * 8 else float.hex(v)
        v = int.from_bytes(b, "big", signed=(k == "s"))
        return str(v) if k == "s" else (f"{v:#x}" + ("ull" if sz == 8 else "u") if v else "0")
    if t in typer.recs:
        size, fields = typer.recs[t]
        if t.startswith("union "):
            # premier membre seulement ; signale des octets non nuls au-delà
            # EN: first member only; reports non-null bytes beyond
            first = next((f for f in fields if f[0] == 1), None)
            if first is None:
                return "{0}"
            fs = typer.size(first[2])
            if any(ctx.data[off + fs:off + size]):
                problems.append(f"union {t} : octets non nuls hors du premier membre")
            return "{" + init_of(ctx, typer, first[2], off + first[1], problems) + "}"
        vals = []
        for depth, foff, fty, fname in fields:
            if depth != 1:
                continue
            if foff is None:
                problems.append(f"champ de bits dans {t}")
                return "{0}"
            vals.append(init_of(ctx, typer, fty, off + foff, problems))
        while vals and vals[-1] in ("0", "{0}"):
            vals.pop()
        return "{" + ", ".join(vals) + "}" if vals else "{0}"
    problems.append(f"type inconnu : {ty}")
    return "{0}"


# --- hôtes et déclarations ---------------------------------------------------------------------------------------
# EN: --- hosts and declarations --------------------------------------------------------------------------------------

def find_hosts(src, names):
    files = {f: open(f).read() for f in glob.glob(os.path.join(src, "*", "*.[ch]"))}
    tsv_dir = {}
    for t in glob.glob(os.path.join(src, "*", "globals.tsv")):
        for line in open(t):
            k = line.split("\t")[0]
            if k and not k.startswith("#"):
                tsv_dir.setdefault(k, os.path.dirname(t))
    decl = {}
    for n in names:
        pat = re.compile(r"extern\s+([^;{}()]*?(?:\(\s*\*\s*)?)\b" + re.escape(n) + r"\b([^;]*);")
        cands = []
        for f, t in files.items():
            m = pat.search(t)
            if m:
                cands.append((f, m.group(0)))
        cs = [c for c in cands if c[0].endswith(".c")]
        if not cs and cands:
            # déclarée dans un en-tête seulement : un .c du même dossier qui l'inclut
            # EN: declared in a header only: a .c of the same folder that includes it
            h = cands[0][0]
            hb = os.path.basename(h)
            inc = [f for f in files if f.endswith(".c") and f'"{hb}"' in files[f] or f.endswith(".c") and
                   f'/{hb}"' in files[f]]
            same = [f for f in inc if os.path.dirname(f) == os.path.dirname(h)]
            cs = [((same or inc or [None])[0], cands[0][1])] if (same or inc) else []
        if cs:
            # de préférence un fichier du dossier qui enregistre la globale (son globals.tsv) : le type y est complet
            # EN: preferably a file of the folder that registers the global (its globals.tsv): the type is complete
            # there
            home = tsv_dir.get(n)
            cs.sort(key=lambda c: (os.path.dirname(c[0]) != home, c[0]))
            decl[n] = cs[0]
    return decl


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", default=os.path.join(ROOT, "src"))
    ap.add_argument("--apply", action="store_true", help="écrit les blocs dans les fichiers hôtes de --src")
    ap.add_argument("--names", default=os.path.join(ROOT, "build/native_inventory.tsv"))
    o = ap.parse_args()
    ctx = Ctx(o.src)
    names = [l.split("\t")[1] for l in open(o.names) if l.startswith("globale\t")]
    # globales déjà générées (blocs R3_NATIVE existants) : gardées, sinon une nouvelle passe les retirerait
    # EN: already generated globals (existing R3_NATIVE blocks): kept, otherwise a new pass would remove them
    for f in glob.glob(os.path.join(o.src, "*", "*.c")):
        t = open(f).read()
        i = t.find(BEGIN)
        if i >= 0:
            # chaque définition finit par « /* données+0x… */ » : la globale se retrouve par son décalage
            # EN: each definition ends with "/* données+0x… */": the global is found again by its offset
            by_off = collections.defaultdict(list)
            for n_, (o_, _s) in ctx.globs.items():
                by_off[o_].append(n_)
            for m in re.finditer(r"^(.*?);\s*/\* données\+(0x[0-9a-f]+) \*/", t[i:], re.M):
                for n_ in by_off.get(int(m.group(2), 16), []):
                    if re.search(r"\b" + re.escape(n_) + r"\b", m.group(1)):
                        names.append(n_)
    names = sorted(n for n in set(names) if n in ctx.globs)
    hosts = find_hosts(o.src, names)
    by_host = collections.defaultdict(list)
    for n, (h, d) in hosts.items():
        by_host[h].append((n, d))
    if o.apply:
        # blocs générés retirés partout d'abord : une globale peut changer de fichier hôte d'une passe à l'autre
        # EN: generated blocks removed everywhere first: a global may change host file from one pass to the next
        for f in glob.glob(os.path.join(o.src, "*", "*.c")):
            t = open(f).read()
            i = t.find(BEGIN)
            if i >= 0 and f not in by_host:
                j = t.index(END, i) + len(END) + 1
                open(f, "w").write(t[:i].rstrip("\n") + "\n" + t[j:])
    out_dir = os.path.join(ROOT, "build/native_globals")
    os.makedirs(out_dir, exist_ok=True)
    stats = collections.Counter()
    problems_all = []
    for h, items in sorted(by_host.items()):
        probe = os.path.join(out_dir, "sonde.c")
        lines = [f'#include "{os.path.abspath(h)}"']
        for n, d in items:
            is_arr = re.search(r"\b" + re.escape(n) + r"\s*\[", d) is not None
            # sizeof force le calcul de la disposition (sinon -fsyntax-only ne la vide pas)
            # EN: sizeof forces the computation of the layout (otherwise -fsyntax-only does not dump it)
            lines.append(f"struct r3p_{n} {{ __typeof__({n}{'[0]' if is_arr else ''}) v; }};"
                         f" int r3s_{n} = sizeof(struct r3p_{n});")
        open(probe, "w").write("\n".join(lines) + "\n")
        r = subprocess.run([CLANG, "--target=i386-unknown-linux-gnu", "-fsyntax-only", "-funsigned-char", "-w",
                            "-D_Static_assert(a,b)=", "-DR3_NATIVE", "-I", o.src, "-Xclang", "-fdump-record-layouts-canonical",
                            probe], capture_output=True, text=True)
        typer = Typer(parse_layouts(r.stdout))
        ctx.aliases = {}
        ctx.anon = {}
        defs = []
        for n, d in sorted(items):
            off, size = ctx.globs[n]
            rec = typer.recs.get(f"struct r3p_{n}")
            if rec is None:
                problems_all.append(f"{n} ({h}) : type illisible par clang")
                stats["échec"] += 1
                continue
            vty = next((f[2] for f in rec[1] if f[0] == 1 and f[3] == "v"), None)
            esz = typer.size(vty)
            is_arr = re.search(r"\b" + re.escape(n) + r"\s*\[", d) is not None
            m = re.search(r"\b" + re.escape(n) + r"\s*((?:\[[^\]]*\])+)", d)
            dims = m.group(1) if m else ""
            if is_arr and "[]" in dims:
                count = max(1, size // esz) if size else 1
                dims = dims.replace("[]", f"[{count}]", 1)
            full_ty = vty + "".join(re.findall(r"\[[^\]]*\]", dims)) if is_arr else vty
            # le type de la définition reprend la déclaration (sans « extern »), avec la taille si elle manquait
            # EN: the type of the definition takes up the declaration (without "extern"), with the size if it was
            # missing
            decl_txt = re.sub(r"^extern\s+", "", d).rstrip(";")
            decl_txt = re.sub(r"\b" + re.escape(n) + r"\s*\[\]", f"{n}[{dims[1:dims.index(']')]}]", decl_txt) \
                if is_arr and "[]" in decl_txt else decl_txt
            problems = []
            ctx.problems = problems
            if is_arr:
                if re.match(r"\[(\d+)\]", dims):
                    count = int(re.match(r"\[(\d+)\]", dims).group(1))
                else:
                    # taille donnée par une macro (ex. [GAM_C_lNbBlockChecks]) : nombre d'éléments d'après la taille
                    # enregistrée (registre, en octets 32 bits ; même élément en 32 et 64 bits pour les scalaires)
                    # EN: size given by a macro (e.g. [GAM_C_lNbBlockChecks]): number of elements from the registered
                    # size (registry,
                    # in 32-bit bytes; same element in 32 and 64 bits for scalars)
                    count = max(1, size // esz) if size else 1
                if "[]" in d:
                    # taille inconnue dans le C : celle du registre est une borne ; on s'arrête au premier élément
                    # dont les octets ne collent pas au type (pointeur relogé dans un champ entier)
                    # EN: size unknown in the C: that of the registry is a bound; stop at the first element
                    # whose bytes do not fit the type (relocated pointer in an integer field)
                    for k in range(count):
                        pk = []
                        ctx.problems = pk
                        init_of(ctx, typer, vty, off + k * esz, pk)
                        if any("vue C à revoir" in x for x in pk) or ("(*)" in vty and any("sans nom" in x for x in pk)):
                            if k == 0:
                                # le premier élément déjà ne colle pas : vue C à revoir ; taille du registre gardée,
                                # valeur initiale NON reprise (zéros)
                                # EN: already the first element does not fit: C view to review; registry size kept,
                                # initial value NOT taken (zeros)
                                problems.append(f"tableau de taille inconnue : vue C incompatible dès le premier "
                                                f"élément, {count} éléments à zéro (VALEUR NON REPRISE)")
                                count = -count
                            else:
                                problems.append(f"tableau de taille inconnue : {k} éléments (registre : {count})")
                                count = k
                            break
                    ctx.problems = problems
                    decl_txt = re.sub(r"\b" + re.escape(n) + r"\s*\[\d+\]", f"{n}[{count}]", decl_txt)
                zero = count < 0
                count = abs(count)
                decl_txt = re.sub(r"\b" + re.escape(n) + r"\s*\[-?\d+\]", f"{n}[{count}]", decl_txt)
                arr_ty = vty + f"[{count}]"
                val = "{0}" if zero else init_of(ctx, typer, arr_ty, off, problems)
            else:
                val = init_of(ctx, typer, vty, off, problems)
            if typer.size(full_ty if not is_arr else vty) and size and not is_arr and typer.size(vty) != size:
                problems.append(f"taille {typer.size(vty)} (C, i386) ≠ {size} (registre)")
            stats["non nulle" if val not in ("{0}", "0") else "nulle"] += 1
            for p in problems:
                problems_all.append(f"{n} ({os.path.relpath(h, o.src)}) : {p}")
            init = "" if val in ("{0}", "0") else f" = {val}"
            defs.append(f"{decl_txt}{init};   /* données+{off:#x} */")
        # R3_ASM_NAME : préfixe des symboles C de la plate-forme (« _ » sous Mach-O, rien sous ELF)
        # EN: R3_ASM_NAME: prefix of the platform's C symbols ("_" under Mach-O, nothing under ELF)
        alias_lines = ['#ifndef R3_ASM_NAME', '#ifdef __APPLE__', '#define R3_ASM_NAME(s) "_" s', '#else',
                       '#define R3_ASM_NAME(s) s', '#endif', '#endif']
        alias_lines += [f'extern char {a}[] __asm__(R3_ASM_NAME("{s}"));' for a, s in sorted(ctx.aliases.items())]
        alias_lines += [v for _, v in sorted(ctx.anon.items())]
        block = "\n".join([BEGIN] + alias_lines + defs + [END]) + "\n"
        rel = os.path.relpath(h, o.src).replace("/", "_")
        open(os.path.join(out_dir, rel + ".inc"), "w").write(block)
        if o.apply:
            txt = open(h).read()
            i = txt.find(BEGIN)
            if i >= 0:
                j = txt.index(END, i) + len(END) + 1
                txt = txt[:i] + txt[j:]
            open(h, "w").write(txt.rstrip("\n") + "\n\n" + block)
    missing = sorted(set(names) - set(hosts))
    print(f"{sum(len(v) for v in by_host.values())} globales dans {len(by_host)} fichiers hôtes ; {dict(stats)} ; "
          f"sans hôte : {missing}")
    if problems_all:
        print(f"{len(problems_all)} problème(s) :")
        print("\n".join("  " + p for p in problems_all[:60]))


if __name__ == "__main__":
    main()
