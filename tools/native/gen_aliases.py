#!/usr/bin/env python3
"""
gen_aliases.py [--src SRC] [JOURNAL_DE_LIEN] : alias d'édition de liens natifs pour les fonctions de l'original qui
ont le même code qu'une fonction déjà écrite (leur décalage figure dans le commentaire d'en-tête de cette fonction,
ex. « /* 0x164790 0x164840 — … */ » : RND_fn_ulGetUnsignedLongRandomValue = RND_fn_lGetLongRandomValue). Le code de
référence ne les écrit pas deux fois ; le portage les relie par alias. Écrit build/native_aliases.txt (« alias
cible », noms C) : à passer à l'éditeur de liens (-Wl,-alias,_cible,_alias sous macOS ; --defsym=alias=cible sous
ELF). Avec JOURNAL_DE_LIEN : seulement les symboles non définis qu'il liste.
"""
import argparse, glob, os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.dirname(HERE))
import difftest as dt  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("--src", default=os.path.join(ROOT, "src"))
ap.add_argument("log", nargs="?")
o = ap.parse_args()
cmap = {}
# même lecture que le banc (difftest.discover : commentaire d'en-tête borné, puis définition), mais les décalages
# peuvent continuer sur les lignes suivantes du commentaire (« * 0x125300 0x128980 … : fonction vide »)
pat = re.compile(r"/\*\s*((?:0x[0-9a-f]+(?:[ ,]|\n\s*\*\s*)*)+)[^*]*(?:\*(?!/)[^*]*)*\*/\s*\n"
                 r"(?:static\s+)?[A-Za-z_][\w \*]*?\b([A-Za-z_]\w*)\s*\([^;{]*\)\s*\{", re.S)
for f in glob.glob(os.path.join(o.src, "*", "*.c")):
    for m in pat.finditer(open(f).read()):
        for x in re.findall(r"0x[0-9a-f]+", m.group(1)):
            cmap.setdefault(int(x, 16), m.group(2))
names = {}
for line in open(os.path.join(ROOT, "build/functions.tsv")):
    p = line.split("\t")
    names.setdefault(dt.base_name(p[2]), int(p[0], 16))
want = None
if o.log:
    want = set(re.findall(r'^  "_(\w+)", referenced from:', open(o.log).read(), re.M))
out = []
for n, off in sorted(names.items()):
    tgt = cmap.get(off)
    if tgt and tgt != n and (want is None or n in want):
        out.append((n, tgt))
open(os.path.join(ROOT, "build/native_aliases.txt"), "w").write("".join(f"{a} {b}\n" for a, b in out))
print(len(out), "alias")
