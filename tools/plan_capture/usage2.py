#!/usr/bin/env python3
"""Comme tools/ai_usage.py, mais compte aussi, par niveau : types de nœuds, opérateurs (type 2), méta-actions
(type 5), champs (type 9). Écrit usage2.json : {"type:N" | "operator:N" | "metaaction:N" | "field:N" : {niveau: nb}}

EN: Like tools/ai_usage.py, but also counts, per level: node types, operators (type 2), meta-actions (type 5),
fields (type 9). Writes usage2.json: {"type:N" | "operator:N" | "metaaction:N" | "field:N" : {level: count}}"""
import glob, json, os, struct
from collections import defaultdict
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../..'))
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
DATA = R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
KIND_OF_TYPE = {0: "keyword", 1: "condition", 3: "function", 4: "procedure"}
idmap = json.load(open(ROOT + '/build/ai_idmap.json'))


def scan(buf):
    found = defaultdict(int)
    n = len(buf) // 4
    i = 0
    while i + 2 <= n:
        if buf[4 * i + 7] != 8 or buf[4 * i:4 * i + 7] != b"\0" * 7:
            i += 1
            continue
        end = 4 * i
        nodes = []
        pos = end - 8
        while pos >= 0:
            lParam, skip, depth, typ = struct.unpack_from(">iHBB", buf, pos)
            if skip != 0 or typ > 41 or depth == 0 or typ == 8:
                break
            kind = KIND_OF_TYPE.get(typ)
            if kind and str(lParam) not in idmap[kind]:
                break
            if typ == 5 and not (0 <= lParam < 13):
                break
            nodes.append((lParam, depth, typ))
            pos -= 8
        nodes.reverse()
        start = next((k for k, nd in enumerate(nodes) if nd[1] == 1), None)
        if start is not None:
            tree = nodes[start:]
            if len(tree) >= 4 and all(tree[k + 1][1] <= tree[k][1] + 1 for k in range(len(tree) - 1)):
                for lParam, depth, typ in tree:
                    found[f'type:{typ}'] += 1
                    if typ == 2:
                        found[f'operator:{lParam}'] += 1
                    elif typ == 5:
                        found[f'metaaction:{lParam}'] += 1
                    elif typ == 9:
                        found[f'field:{lParam}'] += 1
        i += 2
    return found


usage = defaultdict(dict)
files = sorted(glob.glob(os.path.join(DATA, "*.lvl")) + glob.glob(os.path.join(DATA, "*", "*.lvl")))
for f in files:
    lv = os.path.relpath(f, DATA).split('/')[0].replace('.lvl', '')
    for k, c in scan(open(f, 'rb').read()).items():
        usage[k][lv] = c
json.dump(usage, open(os.path.dirname(os.path.abspath(__file__)) + '/usage2.json', 'w'), indent=1, sort_keys=True)
for k in sorted(usage, key=lambda k: (k.split(':')[0], int(k.split(':')[1]))):
    if not k.startswith('operator'):
        print(k, len(usage[k]), sorted(usage[k])[:6])
