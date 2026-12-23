import glob, json, os, struct, sys
from collections import defaultdict
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
DATA = R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../..'))
idmap = json.load(open(ROOT + '/build/ai_idmap.json'))
KIND = {0: "keyword", 1: "condition", 3: "function", 4: "procedure"}
def trees(buf):
    n = len(buf) // 4; i = 0
    while i + 2 <= n:
        if buf[4*i+7] != 8 or buf[4*i:4*i+7] != b"\0"*7:
            i += 1; continue
        nodes = []; pos = 4*i - 8
        while pos >= 0:
            lp, skip, depth, typ = struct.unpack_from(">iHBB", buf, pos)
            if skip or typ > 41 or depth == 0 or typ == 8: break
            k = KIND.get(typ)
            if k and str(lp) not in idmap[k]: break
            nodes.append((lp, depth, typ)); pos -= 8
        nodes.reverse()
        s = next((k for k, nd in enumerate(nodes) if nd[1] == 1), None)
        if s is not None:
            t = nodes[s:]
            if len(t) >= 4 and all(t[k+1][1] <= t[k][1]+1 for k in range(len(t)-1)):
                yield t
        i += 2
res = defaultdict(lambda: defaultdict(int))
for f in sorted(glob.glob(os.path.join(DATA, "*.lvl")) + glob.glob(os.path.join(DATA, "*", "*.lvl"))):
    lv = os.path.relpath(f, DATA).split('/')[0].replace('.lvl', '')
    for t in trees(open(f, 'rb').read()):
        for k, (lp, d, ty) in enumerate(t):
            if ty == 4 and lp in (653, 859, 860) and k+1 < len(t) and t[k+1][1] == d+1:
                c = t[k+1]
                key = f'{lp}:' + (str(c[0]) if c[2] == 12 else f'(nœud type {c[2]})')
                res[key][lv] += 1
out = {k: dict(v) for k, v in res.items()}
json.dump(out, open('ago_types.json', 'w'), indent=1, sort_keys=True)
for k in sorted(out, key=lambda s: (s.split(':')[0], s.split(':')[1].rjust(8))):
    print(k, len(out[k]), sorted(out[k])[:12])
