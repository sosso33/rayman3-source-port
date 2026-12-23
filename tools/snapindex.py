#!/usr/bin/env python3
"""snapindex.py : index des instantanés pris en jeu ($R3ENV/snap*) : jeu, instantané, fonction capturée,
niveau en cours (g_stEngineStructure.szLevelName). Écrit build/snapindex.tsv ; sert à choisir un état réel pour
graft.py (un instantané du bon niveau).

EN: snapindex.py: index of the snapshots taken in game ($R3ENV/snap*): game, snapshot, captured function,
current level (g_stEngineStructure.szLevelName). Writes build/snapindex.tsv; used to choose a real state for
graft.py (a snapshot of the right level)."""
import glob, os, re, struct, sys, bisect
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import snaptest as st  # noqa: E402
ROOT = os.path.dirname(HERE)
ENGINE = 0x275558 + 1           # GAM_g_stEngineStructure.szLevelName (src/gam/gam_engine_struct.h)
names = {}
for l in open(os.path.join(ROOT, "build/functions.tsv")):
    p = l.split("\t"); names[int(p[0], 16)] = p[2].split("__")[0]
out = ["jeu\tinstantané\tfonction\tniveau"]
for s in sorted(glob.glob(R3ENV + "/snap*")):
    if not os.path.isdir(s):
        continue
    for d in sorted(glob.glob(os.path.join(s, "*_*"))):
        b = os.path.basename(d)
        if not re.match(r"[0-9a-f]{8}_\d+$", b):
            continue
        lvl = "?"
        try:
            snap = st.Snapshot(d, os.path.join(s, "pages"))
            a = snap.regs["r2"] - 0x8000 + ENGINE
            pages = {pa: h for pa, h, _ in snap.pages}
            pa = a & ~0xFFF
            raw = snap.page(pages[pa])[a - pa:a - pa + 30]
            if pa + 0x1000 < a + 30 and pa + 0x1000 in pages:
                raw += snap.page(pages[pa + 0x1000])
            lvl = raw.split(b"\0")[0].decode("latin-1") or "-"
        except Exception:
            pass
        out.append(f"{os.path.basename(s)}\t{b}\t{names.get(int(b[:8], 16) - st.CODE_BASE, '?')}\t{lvl}")
open(os.path.join(ROOT, "build/snapindex.tsv"), "w").write("\n".join(out) + "\n")
from collections import Counter
print(len(out) - 1, "instantanés ;", Counter(l.split("\t")[3] for l in out[1:]).most_common(40))
