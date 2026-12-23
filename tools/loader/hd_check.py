"""hd_check.py ZONE : contrôle d'un parcours HD (build/loader_claims_hd_<zone>.json) par le .dbg de la zone (oracle des
allocations HD) : type .dbg des mots relogés non atteints et de leurs cibles ; instances typées par walk.py dont le
début ne tombe pas sur une allocation .dbg du type attendu (échantillon). Prototype (2026-12-14).

EN: hd_check.py ZONE: check of an HD traversal (build/loader_claims_hd_<zone>.json) by the .dbg of the area
(oracle of the HD allocations): .dbg type of the relocated words not reached and of their targets; instances
typed by walk.py whose start does not fall on a .dbg allocation of the expected type (sample). Prototype
(2026-12-14)."""
import sys, os, json, struct, bisect, collections
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'hd')); import dbg  # noqa: E402
X = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../RaymanXBLA_Extracted/GAMEDATABIN')) + '/'
z = sys.argv[1]
base = X + z
d = dbg.Dbg(base + '.dbg')
allocs = sorted((o, o + max(n, 1) * d.types[i][1], d.types[i][0]) for i in range(len(d.types)) for o, n in d.par_type[i] if o > 0)
starts = [a[0] for a in allocs]
def owner(o):
    k = bisect.bisect_right(starts, o) - 1
    best = None
    while k >= 0 and o - starts[k] < 1 << 16:
        a = allocs[k]
        if a[0] <= o < a[1] and (best is None or a[1] - a[0] < best[1] - best[0]): best = a
        k -= 1
    return best
area = open(base + '.lvl', 'rb').read()[4:]
p = open(base + '.ptr', 'rb').read(); n = struct.unpack('>I', p[:4])[0]
P = {o: t for t, o in struct.iter_unpack('>II', p[4:4 + 8 * n])}
cl = json.load(open(os.path.join(ROOT, 'build', f'loader_claims_hd_{z.replace("/", "_")}.json')))['claim']
un = [o for o in P if str(o) not in cl]
c = collections.Counter(); ex = {}
for o in un:
    a = owner(o); tgt = struct.unpack_from('>I', area, o)[0]
    b = owner(tgt) if P[o] == (0 if z == 'fix' else 1) else None
    k = (a[2] if a else '?', b[2] if b else ('autre zone' if P[o] != (0 if z == 'fix' else 1) else '?'))
    c[k] += 1; ex.setdefault(k, (hex(o), hex(a[0]) if a else None, hex(tgt)))
print(f'{z} : {len(un)} mots relogés non atteints (type .dbg du mot → type .dbg de la cible) :')
for k, v in c.most_common(30): print('  ', v, k, ex[k])

# concordance des types : cible de chaque pointeur typé (interne à la zone) contre l'allocation .dbg qui commence là
# EN: type agreement: target of each typed pointer (internal to the area) against the .dbg allocation starting there
byStart = collections.defaultdict(set)
for a0, a1, t in allocs: byStart[a0].add(t)
area_id = 0 if z == 'fix' else 1
conc = collections.defaultdict(collections.Counter)
for o, v in cl.items():
    o = int(o)
    if v[0] != 'typé' or P.get(o) != area_id: continue
    t = v[2].rstrip('[]').strip()
    if t.endswith('*') or not t.startswith('struct'): continue
    tgt = struct.unpack_from('>I', area, o)[0]
    s = byStart.get(tgt)
    conc[t][('début', tuple(sorted(s))) if s else ('dans', owner(tgt)[2] if owner(tgt) else '?')] += 1
bad = 0
print('\nconcordance (type C de la cible → allocation .dbg) :')
for t, c in sorted(conc.items(), key=lambda x: -sum(x[1].values())):
    tot = sum(c.values()); top = c.most_common(3)
    print(f'  {t:45s} {tot:6d}', top)
