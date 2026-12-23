#!/usr/bin/env python3
"""
tb_names.py [--write] : reconstruit build/functions.tsv (export d'IDA) d'après les tables de traceback que
CodeWarrior place après le code de chaque fonction (longueur sur 16 bits, puis « .nom_décoré »).
  - IDA a fusionné environ 400 fonctions avec leur voisine (une entrée en couvre jusqu'à 11) : chaque entrée est
    coupée à la fin de chaque table de traceback qu'elle contient ; la fonction suivante commence au premier mot
    non nul aligné sur 16 octets ;
  - une entrée sans nom (« ? », « sub_… ») ou au nom tronqué prend celui de sa table.
Les débuts d'entrée d'IDA sont conservés (le code déjà écrit et le banc s'y réfèrent). Sans --write : bilan seul ;
avec --write : réécrit build/functions.tsv (original gardé dans build/functions.tsv.ida).

EN: tb_names.py [--write]: rebuilds build/functions.tsv (IDA export) from the traceback tables that CodeWarrior
places after the code of each function (16-bit length, then ".decorated_name").
  - IDA merged about 400 functions with their neighbor (one entry covers up to 11 of them): each entry is cut
    at the end of each traceback table it contains; the next function starts at the first non-null word
    aligned on 16 bytes;
  - an entry without a name ("?", "sub_…") or with a truncated name takes that of its table.
IDA's entry starts are kept (the code already written and the bench refer to them). Without --write: report
only; with --write: rewrites build/functions.tsv (original kept in build/functions.tsv.ida).
"""
import bisect
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from pefreloc import Pef  # noqa: E402

TSV = os.path.join(ROOT, "build/functions.tsv")
TB_NAME = re.compile(rb"\.[A-Za-z_][A-Za-z0-9_<>,:.$~]{2,}")


def tracebacks(code):
    """[(fin de la table, nom décoré)] : nom précédé de sa longueur sur 16 bits.
    EN: [(end of the table, decorated name)]: name preceded by its 16-bit length."""
    out = []
    for m in TB_NAME.finditer(code):
        if int.from_bytes(code[m.start() - 2:m.start()], "big") == len(m.group(0)):
            out.append(((m.end() + 3) & ~3, m.group(0)[1:].decode()))
    return out


def next_start(code, end, limit):
    a = (end + 15) & ~15
    while a < limit and code[a:a + 4] == b"\0\0\0\0":
        a += 16
    return a


def entry_points(p, code):
    """Débuts de fonction certains : cibles des vecteurs de transition (mot vers le code suivi du TOC) et des `bl`,
    quand le mot qui précède est une frontière (remplissage nul, `blr`, ou texte d'une table de traceback) — ce
    qui écarte les entrées multiples des routines de sauvegarde des registres flottants.

    EN: Certain function starts: targets of the transition vectors (word to code followed by the TOC) and of the
    `bl`, when the preceding word is a boundary (null padding, `blr`, or text of a traceback table) — which rules
    out the multiple entries of the floating-point register save routines."""
    import collections
    import struct
    data = p.sections[1]["data"]
    cand = [o for o, (k, _) in p.relocs.items() if k == "code" and p.relocs.get(o + 4, (None,))[0] == "data"]
    toc = collections.Counter(struct.unpack(">I", data[o + 4:o + 8])[0] for o in cand).most_common(1)[0][0]
    tg = {struct.unpack(">I", data[o:o + 4])[0] for o in cand if struct.unpack(">I", data[o + 4:o + 8])[0] == toc}
    for a in range(0, len(code) - 3, 4):
        w = struct.unpack(">I", code[a:a + 4])[0]
        if w >> 26 == 18 and w & 3 == 1:
            d = w & 0x3fffffc
            tg.add(a + (d - 0x4000000 if d & 0x2000000 else d))

    def boundary(t):
        q = code[t - 4:t]
        return q in (b"\0\0\0\0", b"\x4e\x80\x00\x20") or all(32 <= c < 127 or c == 0 for c in q)
    return sorted(t for t in tg if 4 <= t < len(code) and boundary(t))


def split_at_entry_points(p, code, out, tbs):
    """Coupe les entrées qui contiennent un point d'entrée certain (fonctions minuscules dont la table de traceback
    déborde sur l'entrée suivante d'IDA). Chaque morceau prend le nom de la première table qui finit après son
    début ; une entrée suivante qui porte ce même nom et commence avant la fin de la table est un faux début
    (milieu de la table) : elle est rattachée au morceau.

    EN: Cuts the entries that contain a certain entry point (tiny functions whose traceback table overflows onto the
    next IDA entry). Each piece takes the name of the first table that ends after its start; a following entry
    that bears this same name and starts before the end of the table is a false start (middle of the table): it is
    attached to the piece."""
    ends = [e for e, _ in tbs]
    rows = sorted(out, key=lambda r: int(r[0], 16))
    starts = {int(r[0], 16) for r in rows}
    spans = sorted((int(r[0], 16), int(r[0], 16) + int(r[1])) for r in rows)
    sst = [a for a, _ in spans]

    def inside(t):
        k = bisect.bisect_right(sst, t) - 1
        return k >= 0 and spans[k][0] < t < spans[k][1]
    new_starts = [t for t in entry_points(p, code) if t not in starts and inside(t)]
    if not new_starts:
        return rows, 0
    allst = sorted(starts | set(new_starts))
    limit = {int(r[0], 16): int(r[0], 16) + int(r[1]) for r in rows}
    info = {int(r[0], 16): r for r in rows}
    cut = set()                     # entrées d'IDA coupées : leur premier morceau est renommé d'après sa table | EN: cut IDA entries: their first piece is renamed from its table
    for t in new_starts:
        k = bisect.bisect_right(allst, t) - 1
        while k >= 0 and allst[k] in new_starts:
            k -= 1
        if k >= 0:
            cut.add(allst[k])
    res = []
    for i, s in enumerate(allst):
        end = allst[i + 1] if i + 1 < len(allst) else max(limit.values())
        r = list(info[s]) if s in info else [f"{s:#08x}", "0", "?", ""]
        if s in new_starts or s in cut:
            # nom : premier « .nom_décoré » de la table qui suit le code du morceau (sans exiger le mot de longueur,
            # que certaines petites tables n'ont pas au même endroit)
            # EN: name: first ".decorated_name" of the table that follows the code of the piece (without requiring the
            # length
            # word, which some small tables do not have at the same place)
            m = TB_NAME.search(code, s, end + 0x40)
            if m and not (s in cut and m.start() >= end):
                n = int.from_bytes(code[m.start() - 2:m.start()], "big")    # longueur, quand elle est là | EN: length, when it is there
                txt = m.group(0)[:n] if 3 <= n <= len(m.group(0)) else m.group(0)
                r[2] = txt[1:].decode()
            elif s in new_starts and m is None:
                r[2] = "?"          # morceau sans table : la fin de la fonction est dans l'entrée suivante d'IDA | EN: piece without a table: the end of the function is in the next IDA entry
        r[1] = str(end - s)
        res.append(r)
    # morceau sans table suivi d'une entrée d'IDA : ce début d'IDA était faux (milieu de fonction), on les réunit
    # EN: piece without a table followed by an IDA entry: this IDA start was wrong (middle of function), they are
    # joined
    joined = []
    for r in res:
        if joined and joined[-1][2] == "?" and int(joined[-1][0], 16) in new_starts:
            joined[-1][1] = str(int(joined[-1][1]) + int(r[1]))
            joined[-1][2] = r[2]
            continue
        joined.append(r)
    res = joined
    # faux débuts : même nom que le morceau précédent et commencent avant la fin de sa table
    # EN: false starts: same name as the previous piece and start before the end of its table
    merged = []
    for r in res:
        s = int(r[0], 16)
        if merged and r[2] == merged[-1][2] and int(merged[-1][0], 16) in new_starts:
            j = bisect.bisect_right(ends, int(merged[-1][0], 16))
            if j < len(ends) and s < ends[j]:
                merged[-1][1] = str(int(merged[-1][1]) + int(r[1]))
                continue
        merged.append(r)
    return merged, len(new_starts)


def main():
    write = "--write" in sys.argv
    p = Pef(os.path.join(ROOT, "../mac/fragments/00_Rayman_3.pef"))
    code = p.code
    src = TSV + ".ida" if os.path.exists(TSV + ".ida") else TSV
    rows = [l.split("\t") for l in open(src).read().split("\n") if l.strip()]
    tbs = tracebacks(code)
    ends = [e for e, _ in tbs]
    out, split, renamed = [], 0, 0
    for r in rows:
        off, size = int(r[0], 16), int(r[1])
        lo, hi = bisect.bisect_left(ends, off + 1), bisect.bisect_right(ends, off + size)
        starts, names, start = [], [], off
        for e, name in tbs[lo:hi]:
            if start >= off + size:
                break
            starts.append(start)
            names.append(name)
            start = next_start(code, e, off + size)
        # taille = jusqu'au début de la suivante, remplissage compris (convention d'IDA) ; le dernier morceau va
        # jusqu'à la fin de l'entrée d'IDA (une fin sans table lui reste rattachée)
        # EN: size = up to the start of the next, padding included (IDA's convention); the last piece goes up to the end
        # of
        # the IDA entry (an end without a table stays attached to it)
        bounds = starts[1:] + [off + size]
        pieces = [(s, b - s, n) for s, b, n in zip(starts, bounds, names)]
        if not pieces:
            out.append(r)
            continue
        split += len(pieces) - 1
        for i, (s, sz, name) in enumerate(pieces):
            if i == 0:
                q = list(r)
                q[1] = str(sz)
                if q[2] == "?" or q[2].startswith("sub_") or not q[2].split("__")[0]:
                    renamed += q[2] != name
                    q[2] = name
                out.append(q)
            else:
                out.append([f"{s:#08x}", str(sz), name, ""])
    out, hidden = split_at_entry_points(p, code, out, tbs)
    print(f"{len(rows)} entrées d'IDA -> {len(out)} fonctions ({split} séparées, {renamed} renommées, "
          f"{hidden} débuts cachés retrouvés par les points d'entrée)")
    if write:
        if not os.path.exists(TSV + ".ida"):
            shutil.copy(TSV, TSV + ".ida")
        open(TSV, "w").write("\n".join("\t".join(r) for r in out) + "\n")


if __name__ == "__main__":
    main()
