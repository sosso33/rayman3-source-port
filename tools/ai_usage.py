#!/usr/bin/env python3
"""
ai_usage.py [--json SORTIE] : quels niveaux utilisent quelles procédures, fonctions, conditions, méta-actions et
mots-clés de l'IA ? Parcourt les fichiers .lvl des données Mac (GAMEDATABIN) à la recherche des arbres de
comportement : suites de nœuds tdstNodeInterpret de 8 octets (paramètre sur 32 bits, uwNodeToSkip nul sur disque,
profondeur, type), gros-boutiens, profondeurs cohérentes (la première à 1, chaque suivante au plus un niveau plus
bas que la précédente), types connus, identifiants dans les tables, et terminées par un nœud « fin d'arbre »
(paramètre 0, profondeur 0, type 8). Les correspondances d'identifiant à fonction viennent de build/ai_idmap.json (tables de l'IA du
fragment). Heuristique : une suite courte peut être fortuite, d'où une longueur minimale.

EN: ai_usage.py [--json OUTPUT]: which levels use which AI procedures, functions, conditions, meta-actions
and keywords? Scans the .lvl files of the Mac data (GAMEDATABIN) for behavior trees: sequences of 8-byte
tdstNodeInterpret nodes (32-bit parameter, uwNodeToSkip null on disk, depth, type), big-endian,
consistent depths (the first at 1, each following one at most one level deeper than the previous), known
types, identifiers within the tables, and terminated by an "end of tree" node (parameter 0, depth 0, type
8). The identifier-to-function mappings come from build/ai_idmap.json (AI tables of the fragment).
Heuristic: a short sequence may be fortuitous, hence a minimum length.
"""
import argparse
import glob
import json
import os
import struct
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
DATA = R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
KIND_OF_TYPE = {0: "keyword", 1: "condition", 3: "function", 4: "procedure", 5: "metaaction"}
VALID_TYPES = set(range(0, 42))
MIN_NODES = 4


def scan(buf, idmap, fmt=">iHBB"):
    """-> {(genre, identifiant): nombre} | EN: -> {(kind, identifier): count}"""
    found = defaultdict(int)
    n = len(buf) // 4
    i = 0
    while i + 2 <= n:
        # une fin d'arbre (paramètre 0, profondeur 0, type 8) ; on remonte pour trouver le début de l'arbre
        # EN: an end of tree (parameter 0, depth 0, type 8); walk back up to find the start of the tree
        if buf[4 * i + 7] != 8 or buf[4 * i:4 * i + 7] != b"\0" * 7:
            i += 1
            continue
        end = 4 * i
        nodes = []
        pos = end - 8
        while pos >= 0:
            lParam, skip, depth, typ = struct.unpack_from(fmt, buf, pos)
            if skip != 0 or typ not in VALID_TYPES or depth == 0 or typ == 8:
                break
            kind = KIND_OF_TYPE.get(typ)
            if kind and str(lParam) not in idmap[kind]:
                break
            nodes.append((lParam, depth, typ))
            pos -= 8
        nodes.reverse()
        # cohérence des profondeurs, à partir du premier nœud de profondeur 1
        # EN: depth consistency, from the first node of depth 1
        start = next((k for k, nd in enumerate(nodes) if nd[1] == 1), None)
        if start is not None:
            tree = nodes[start:]
            ok = len(tree) >= MIN_NODES and all(tree[k + 1][1] <= tree[k][1] + 1 for k in range(len(tree) - 1))
            if ok:
                for lParam, depth, typ in tree:
                    kind = KIND_OF_TYPE.get(typ)
                    if kind:
                        found[(kind, lParam)] += 1
        i += 2
    return found


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--json", default=os.path.join(ROOT, "build/ai_usage.json"))
    ap.add_argument("--data", default=DATA, help="dossier GAMEDATABIN (défaut : données Mac)")
    ap.add_argument("--le", action="store_true", help="données petit-boutiennes (version PC)")
    o = ap.parse_args()
    idmap = json.load(open(os.path.join(ROOT, "build/ai_idmap.json")))
    files = sorted(glob.glob(os.path.join(o.data, "*.lvl")) + glob.glob(os.path.join(o.data, "*", "*.lvl")))
    fmt = "<iHBB" if o.le else ">iHBB"
    usage = defaultdict(dict)          # "genre:id" -> {niveau: nombre} | EN: "kind:id" -> {level: count}
    for f in files:
        level = os.path.relpath(f, o.data)
        found = scan(open(f, "rb").read(), idmap, fmt)
        for (kind, i), c in found.items():
            usage[f"{kind}:{i}"][level] = c
        print(f"{level:28s} {len(found):5d} identifiants distincts")
    json.dump(usage, open(o.json, "w"), indent=1, ensure_ascii=False, sort_keys=True)


if __name__ == "__main__":
    main()
