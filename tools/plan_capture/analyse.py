#!/usr/bin/env python3
"""Pour chaque fonction de v9_reste.txt : remonte les appelants jusqu'aux déclencheurs. Écrit analyse.json.
reach : « moteur » (atteinte depuis les racines du programme sans passer par une table de l'IA), « ia » (seulement
par des fonctions des tables de l'IA utilisées par au moins un niveau), « ia-morte » (seulement par des entrées de
l'IA qu'aucun niveau n'utilise), « mort » (aucun appelant atteignable).

EN: For each function of v9_reste.txt: goes up the callers to the triggers. Writes analyse.json.
reach: "moteur" (reached from the program roots without going through an AI table), "ia" (only by functions of
the AI tables used by at least one level), "ia-morte" (only by AI entries that no level uses), "mort" (no
reachable caller)."""
import glob, json, os, pickle, re, sys
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
from collections import defaultdict, deque
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../..'))
G = pickle.load(open(HERE + '/graph.pkl', 'rb'))
name, direct, fptr, table, ai_ids = G['name'], G['direct'], G['fptr'], G['table'], G['ai_ids']
for f, n in list(name.items()):
    if not n:
        name[f] = G['full'][f]
BASE = 0x0100e4c0

callers = defaultdict(dict)
for kind, d in (('table', table), ('adresse', fptr), ('direct', direct)):
    for f, ts in d.items():
        for t in ts:
            callers[t][f] = kind

usage = {}
for k, v in json.load(open(ROOT + '/build/ai_usage.json')).items():
    if not k.startswith('metaaction'):
        usage[k] = {x.split('/')[0].replace('.lvl', ''): c for x, c in v.items()}
for k, v in json.load(open(HERE + '/usage2.json')).items():
    if not k.startswith('type:'):
        usage[k] = v
    else:
        usage[k] = v
seen_ids = set(json.load(open(ROOT + '/build/ai_ids_seen.json')))
seen_ids |= set(json.load(open(ROOT + '/build/ai_ids_seen_v7.json')))

# types de champ et de variable de conception : usage non mesuré (supposé utilisé)
# EN: field and design variable types: use not measured (assumed used)
FT_USED = {'fieldtype:%d' % i for i in range(5)}


def id_levels(k):
    if k.startswith('dsgvartype') or k.startswith('fieldtype'):
        return {'?'}
    return set(usage.get(k, {}))


ai_used = {f for f, ids in ai_ids.items() if any(id_levels(k) for k in ids)}
ai_dead = set(ai_ids) - ai_used

captured = set()
for d in glob.glob(R3ENV + '/snap*'):
    if not os.path.isdir(d):
        continue
    for x in os.listdir(d):
        m = re.match(r'([0-9a-f]{8})_\d+$', x)
        if m:
            captured.add(int(m.group(1), 16) - BASE)

edges_all = defaultdict(set)
for d in (direct, fptr, table):
    for f, ts in d.items():
        edges_all[f] |= ts


def fwd(src, block=()):
    s, q = set(src), deque(src)
    while q:
        f = q.popleft()
        for t in edges_all.get(f, ()):
            if t not in s and t not in block:
                s.add(t); q.append(t)
    return s


eng_roots = (G['roots'] | G['data_roots']) - set(ai_ids)
reach_eng = fwd(eng_roots)
reach_ai = fwd(ai_used)
reach_any = fwd(eng_roots | ai_used | ai_dead)


def classify(t):
    if t in reach_eng:
        return 'moteur'
    if t in reach_ai:
        return 'ia'
    if t in reach_any:
        return 'ia-morte'
    return 'mort'


targets = [l.rstrip('\n').split('\t') for l in open(os.path.dirname(HERE) + '/v9_reste.txt') if l.strip()]
out = []
for o, cname, fname in targets:
    t = int(o, 16)
    cl = classify(t)
    # 1) frontière : appelants capturés les plus proches (remontée arrêtée aux fonctions capturées et à l'IA)
    # EN: 1) frontier: closest captured callers (upward walk stopped at captured functions and at the AI)
    dist, parent = {t: 0}, {}
    q = deque([t])
    frontier, ai_anc = [], []
    stop_capt = cl == 'moteur'
    while q:
        f = q.popleft()
        if f in ai_ids:
            ai_anc.append(f)
        if f != t and f in captured:
            frontier.append(f)
            if stop_capt:
                continue
        for c, k in callers.get(f, {}).items():
            if c in dist:
                continue
            if cl != 'moteur' and c in reach_eng and c not in ai_ids:
                continue          # (ne remonte pas dans le moteur depuis du code propre à l'IA) | EN: (does not go up into the engine from AI-specific code)
            dist[c] = dist[f] + 1
            parent[c] = (f, k)
            q.append(c)

    def path(a):
        ch = [a]
        while ch[-1] != t:
            ch.append(parent[ch[-1]][0])
        return [name.get(x, hex(x)) for x in ch]
    ids = {}
    for a in ai_anc:
        for k in ai_ids[a]:
            lv = sorted(id_levels(k))
            ids[k] = dict(fn=name[a], levels=lv, seen=k in seen_ids, d=dist[a])
    cl2 = cl
    if cl == 'ia' and ids and all(not v['levels'] for v in ids.values()):
        cl2 = 'ia-morte'
    out.append(dict(off=o, name=cname, file=fname, reach=cl2, captured_self=t in captured,
                    callers={name.get(c, hex(c)): k for c, k in callers.get(t, {}).items()},
                    frontier=[dict(f=name[f], d=dist[f], path=path(f)) for f in sorted(frontier, key=dist.get)[:5]],
                    ai_ids=ids, nanc=len(dist) - 1))
json.dump(out, open(HERE + '/analyse.json', 'w'), indent=1, ensure_ascii=False)
from collections import Counter
print(Counter(x['reach'] for x in out))
print('moteur', len(reach_eng), 'ia', len(reach_ai), 'capturées', len(captured))
