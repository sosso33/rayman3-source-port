#!/usr/bin/env python3
"""
inventory.py JOURNAL_DE_LIEN : classe les symboles non définis d'une édition de liens native de tout src/
(clang arm64, voir docs/portage_natif.md, « Squelette natif »). Catégories :
  globale     variable globale de l'original (src/*/globals.tsv) : à définir, avec sa valeur initiale lue dans
              la section de données du fragment ;
  fonction    fonction du jeu (build/functions.tsv) pas encore écrite en C ;
  système     import du fragment (bibliothèques Mac, services Win32 imités par le portage, C++ des bibliothèques
              du portage) non fourni par la bibliothèque C de l'hôte ;
  portage     R3_… (src/platform/r3_port.h) ;
  autre       le reste (à examiner).
Écrit build/native_inventory.tsv et affiche le bilan.

EN: inventory.py LINK_LOG: classifies the undefined symbols of a native link of all of src/
(clang arm64, see docs/portage_natif.md, « Squelette natif »). Categories:
  globale     global variable of the original (src/*/globals.tsv): to be defined, with its initial value read
              in the data section of the fragment;
  fonction    game function (build/functions.tsv) not yet written in C;
  système     import of the fragment (Mac libraries, Win32 services imitated by the port, C++ of the port
              libraries) not provided by the host C library;
  portage     R3_… (src/platform/r3_port.h);
  autre       the rest (to examine).
Writes build/native_inventory.tsv and prints the report.
"""
import glob, os, re, sys, collections
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.dirname(HERE))
import difftest as dt  # noqa: E402
import imports  # noqa: E402
from pefreloc import Pef  # noqa: E402

log = open(sys.argv[1]).read()
undef = {}
cur = None
for line in log.splitlines():
    m = re.match(r'^  "_(.+)", referenced from:', line)
    if m:
        cur = m.group(1); undef[cur] = set(); continue
    m = re.match(r"^      \S+ in (\S+)\.c\.o", line)
    if m and cur:
        undef[cur].add(m.group(1).replace("src_", "", 1).replace("_", "/", 1))
glob_names = {}
for f in glob.glob(os.path.join(ROOT, "src", "*", "*.tsv")):
    for line in open(f):
        p = line.rstrip("\n").split("\t")
        if len(p) >= 3 and not p[0].startswith("#") and p[1].startswith("0x"):
            glob_names.setdefault(p[0], (p[1], p[2]))
funcs = {}
for line in open(os.path.join(ROOT, "build/functions.tsv")):
    p = line.split("\t")
    funcs.setdefault(dt.base_name(p[2]), (p[0], int(p[1])))
pef = Pef(dt.FRAGMENT)
imp = set(pef.imports)
rows = []
for s, refs in sorted(undef.items()):
    if s in glob_names:
        cat, info = "globale", f"{glob_names[s][0]} ({glob_names[s][1]} o)"
    elif s.startswith("R3_"):
        cat, info = "portage", ""
    elif s in imp or any(n in imp for n in imports.import_names(s)):
        cat, info = "système", ""
    elif s in funcs:
        cat, info = "fonction", f"{funcs[s][0]} ({funcs[s][1]} o)"
    elif s.startswith("__tv_"):
        cat, info = "autre", "pointeur de fonction (__tv_)"
    else:
        cat, info = "autre", ""
    rows.append((cat, s, info, ",".join(sorted(refs))[:200]))
out = os.path.join(ROOT, "build/native_inventory.tsv")
open(out, "w").write("catégorie\tsymbole\tinfo\tréférencé dans\n" + "".join("\t".join(r) + "\n" for r in rows))
c = collections.Counter(r[0] for r in rows)
print(len(rows), "symboles non définis :", dict(c))
for cat in ("fonction", "système", "portage", "autre"):
    sel = [r for r in rows if r[0] == cat]
    print(f"\n{cat} ({len(sel)}) :", ", ".join(r[1] for r in sel[:60]) + (" …" if len(sel) > 60 else ""))


def family(name):
    """Famille d'une fonction du jeu non écrite : bibliothèque à lier, couche du portage, ou logique du jeu.
    EN: Family of an unwritten game function: library to link, port layer, or game logic."""
    if re.match(r"(png|jpeg)_", name):
        return "bibliothèque (libpng, libjpeg : à lier, pas à décompiler)"
    if (re.match(r"(SND_|mfn_|fs_|f_|fv_)", name) or "usnd" in name or "Sound" in name or "Jingle" in name
            or "Volume" in name or "Postponed" in name):
        return "son (couche usnd : interface seule)"
    if name.startswith("VIDSPE_"):
        return "vidéo (couche du portage)"
    if (re.search(r"DisplayMode|WindowedMode|InitDll|SetModeByString|InitDriver|GetBackBuffer", name)
            or name.startswith("GAMITF_")):
        return "affichage et fenêtre (couche du portage)"
    return "logique du jeu (à écrire)"


fam = collections.defaultdict(list)
for r in rows:
    if r[0] == "fonction":
        fam[family(r[1])].append((r[1], int(re.search(r"\((\d+) o\)", r[2]).group(1))))
print("\nfonctions du jeu non écrites, par famille :")
for k, v in sorted(fam.items(), key=lambda kv: -len(kv[1])):
    print(f"  {k} : {len(v)} fonctions, {sum(s for _, s in v)} octets")
with open(os.path.join(ROOT, "build/native_missing_functions.tsv"), "w") as f:
    f.write("famille\tfonction\toctets\n")
    for k, v in sorted(fam.items()):
        for n, s in sorted(v, key=lambda x: -x[1]):
            f.write(f"{k}\t{n}\t{s}\n")
