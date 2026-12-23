#!/usr/bin/env python3
"""
uncaptured.py [--json SORTIE] : pourquoi des fonctions écrites n'ont-elles encore aucune capture en jeu ? Pour chaque
copie d'origine recompilée (src/) sans instantané dans $R3ENV/snap*, cherche par quels chemins elle peut être
appelée :
  - « moteur » : atteinte depuis les racines du programme (pointeurs vers le code dans les données, hors tables de
    l'IA) par appels directs (bl) : code du moteur, des menus, du chargement… ;
  - « IA commune » / « IA de niveau » : atteinte seulement depuis des fonctions des tables de l'IA (procédures,
    fonctions, conditions, méta-actions, mots-clés : build/ai_idmap.json) que les arbres de comportement utilisent
    dans fix.lvl (tout le jeu) ou seulement dans certains niveaux (build/ai_usage.json, tools/ai_usage.py) ;
  - « IA absente des données » : atteinte seulement par des fonctions de l'IA qu'aucun niveau n'utilise ;
  - « inatteignable » : aucun chemin connu (code mort, ou appel par un pointeur non repéré).
Les méta-actions et mots-clés sont comptés comme communs (le repérage des méta-actions dans les données n'est pas
fiable). Écrit build/uncaptured.json et affiche le bilan.

EN: uncaptured.py [--json OUTPUT]: why do some written functions still have no in-game capture? For each rewritten
original copy (src/) without a snapshot in $R3ENV/snap*, looks for the paths by which it can be
called:
  - "moteur": reached from the program roots (pointers to code in the data, outside the AI tables) by direct
    calls (bl): code of the engine, menus, loading…;
  - "IA commune" / "IA de niveau": reached only from functions of the AI tables (procedures, functions,
    conditions, meta-actions, keywords: build/ai_idmap.json) that the behavior trees use in fix.lvl (the whole
    game) or only in some levels (build/ai_usage.json, tools/ai_usage.py);
  - "IA absente des données": reached only by AI functions that no level uses;
  - "inatteignable": no known path (dead code, or call through a pointer not spotted).
Meta-actions and keywords are counted as common (spotting the meta-actions in the data is not reliable).
Writes build/uncaptured.json and prints the report.
"""
import argparse
import bisect
import glob
import json
import os
import re
import sys
from collections import defaultdict, deque

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from pefreloc import Pef  # noqa: E402
import ppcdis  # noqa: E402
import difftest as dt  # noqa: E402

BASE = 0x0100e4c0
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
SNAPS = R3ENV


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--json", default=os.path.join(ROOT, "build/uncaptured.json"))
    o = ap.parse_args()
    p = Pef(os.path.join(ROOT, "../mac/fragments/00_Rayman_3.pef"))
    lst = ppcdis.code_listing(p, os.path.join(ROOT, "build/code.dis.pkl"))
    rows = [l.rstrip("\n").split("\t") for l in open(os.path.join(ROOT, "build/functions.tsv")) if l.strip()]
    starts = sorted(int(r[0], 16) for r in rows)
    name = {int(r[0], 16): r[2].split("__")[0].lstrip(".") for r in rows}
    size = {int(r[0], 16): int(r[1]) for r in rows}

    def owner(a):
        i = bisect.bisect_right(starts, a) - 1
        return starts[i] if i >= 0 else None

    edges = defaultdict(set)
    for f in starts:
        for ins in ppcdis.insns(p, lst, f, size[f]):
            if ins.mnemonic in ("bl", "b") and ins.op_str.startswith("0x"):
                t = owner(int(ins.op_str, 16))
                if t is not None and t != f:
                    edges[f].add(t)

    idmap = json.load(open(os.path.join(ROOT, "build/ai_idmap.json")))
    usage = json.load(open(os.path.join(ROOT, "build/ai_usage.json")))
    ai_levels = defaultdict(set)          # fonction des tables -> niveaux qui l'utilisent ({"fix"} : tout le jeu) | EN: function of the tables -> levels that use it ({"fix"}: the whole game)
    for kind, ids in idmap.items():
        for i, off in ids.items():
            lv = set(usage.get(f"{kind}:{i}", {}))
            if kind in ("metaaction", "keyword"):
                lv.add("fix.lvl")
            ai_levels[off] |= lv
    ai_funcs = set(ai_levels)

    roots = set()
    for _slot, (kind, val) in p.relocs.items():
        if kind == "code":
            t = owner(val)
            if t is not None and t == val and t not in ai_funcs:
                roots.add(t)

    def bfs(sources):
        seen, q = set(sources), deque(sources)
        while q:
            f = q.popleft()
            for t in edges[f]:
                if t not in seen:
                    seen.add(t)
                    q.append(t)
        return seen

    engine = bfs(roots)
    reach_levels = defaultdict(set)
    reach_by_ai = defaultdict(set)
    for a, lv in ai_levels.items():
        for f in bfs([a]):
            reach_levels[f] |= lv
            reach_by_ai[f].add(a)

    written = {}
    for f, c, offs in dt.discover():
        for off in offs:
            written[off] = (c, os.path.relpath(f, ROOT))
    captured = set()
    for d in glob.glob(os.path.join(SNAPS, "snap*")):
        for x in os.listdir(d):
            m = re.match(r"([0-9a-f]{8})_\d+$", x)
            if m:
                captured.add(int(m.group(1), 16) - BASE)

    out = {}
    for off, (cname, fname) in sorted(written.items()):
        if off in captured:
            continue
        if off in engine:
            cat = "moteur"
        elif off in reach_by_ai:
            lv = reach_levels[off]
            cat = "IA commune" if "fix.lvl" in lv else ("IA de niveau" if lv else "IA absente des données")
        else:
            cat = "inatteignable"
        levels = sorted({os.path.dirname(x) or x for x in reach_levels.get(off, ())} - {"fix.lvl"})
        out[f"{off:#x}"] = dict(name=cname, file=fname, category=cat, levels=levels)
    json.dump(out, open(o.json, "w"), indent=1, ensure_ascii=False)
    from collections import Counter
    c = Counter(v["category"] for v in out.values())
    print(f"{len(written)} copies écrites, {len(written) - len(out)} capturées, {len(out)} sans capture :")
    for k, n in c.most_common():
        print(f"  {k:24s} {n}")


if __name__ == "__main__":
    main()
