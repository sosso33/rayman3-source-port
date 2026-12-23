"""collision_diff.py : collision de Rayman 3 HD contre Mac, niveau par niveau (mesure 2 du plan, §4.5).

Objets de collision (COL_tdstCollideObject) : instances typées par walk.py (Mac : build/loader_claims_<zone>.json ;
HD : build/loader_claims_hd_<zone>.json, données Xbox 360 gros-boutistes). Pour chaque objet : nombre de points,
de faces (éléments « triangles indexés », type 1), sphère englobante. Appariement HD ↔ Mac par sphère (centre et
rayon les plus proches, glouton) ; pour une paire, écart géométrique : distance de chaque point HD au point Mac le
plus proche (grille), et l'inverse. Classement : identique (mêmes points), retouché (écart maximal < 0,5 m),
refait (≥ 0,5 m), HD seul, Mac seul.

  collision_diff.py [zone…]   → build/hd/collision_diff.json et résumé

EN: collision_diff.py: collision of Rayman 3 HD against Mac, level by level (measure 2 of the plan, §4.5).

Collision objects (COL_tdstCollideObject): instances typed by walk.py (Mac: build/loader_claims_<zone>.json;
HD: build/loader_claims_hd_<zone>.json, big-endian Xbox 360 data). For each object: number of points, of faces
("indexed triangles" elements, type 1), bounding sphere. HD ↔ Mac matching by sphere (closest center and
radius, greedy); for a pair, geometric deviation: distance from each HD point to the closest Mac point (grid),
and the reverse. Classification: identical (same points), touched up (maximum deviation < 0.5 m), redone
(≥ 0.5 m), HD only, Mac only.

  collision_diff.py [zone…]   → build/hd/collision_diff.json and summary
"""
import collections, json, math, os, struct, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
MAC = R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
HD = os.environ.get('R3_HD_DATA', os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../RaymanXBLA_Extracted/GAMEDATABIN')))
COLTYPE = 'struct COL_tdstCollideObject'
SEUIL = 0.5


class Zone:
    def __init__(s, base, rel, claims):
        s.a = open(os.path.join(base, rel + '.lvl'), 'rb').read()[4:]
        s.cl = json.load(open(claims))['claim']
        pt = open(os.path.join(base, rel + '.ptr'), 'rb').read(); n = struct.unpack('>I', pt[:4])[0]
        s.ptr = {o: t for t, o in struct.iter_unpack('>II', pt[4:4 + 8 * n])}
        s.zid = 0 if rel == 'fix' else 2 if rel.endswith('/transit') else 1
    def w(s, o): return struct.unpack_from('>I', s.a, o)[0]
    def h(s, o): return struct.unpack_from('>h', s.a, o)[0]
    def f(s, o): return struct.unpack_from('>f', s.a, o)[0]
    def p(s, o):
        v = s.w(o)
        return v if v and s.ptr.get(o) == s.zid and v < len(s.a) else None

    def objets(s):
        cibles = set()
        for o, v in s.cl.items():
            if v[0] == 'typé' and v[2] == COLTYPE:
                t = s.p(int(o))
                if t is not None: cibles.add(t)
        out = []
        for c in sorted(cibles):
            np_, ne = s.h(c), s.h(c + 2)
            pts = []; pl = s.p(c + 8)
            if pl is not None and 0 < np_ < 100000:
                pts = [struct.unpack_from('>3f', s.a, pl + 12 * i) for i in range(np_)]
            faces = 0; tl, el = s.p(c + 12), s.p(c + 16)
            if tl is not None and el is not None and 0 < ne < 10000:
                for i in range(ne):
                    if s.h(tl + 2 * i) == 1:
                        e = s.p(el + 4 * i)
                        if e is not None: faces += max(0, s.h(e + 12))
            out.append(dict(o=c, np=np_, nf=faces, r=s.f(c + 0x1c), c=struct.unpack_from('>3f', s.a, c + 0x20), pts=pts))
        return out


def grille(pts, t=0.5):
    g = collections.defaultdict(list)
    for p in pts: g[(int(p[0] // t), int(p[1] // t), int(p[2] // t))].append(p)
    return g


def dist_max(src, dst):
    """Écart maximal et moyen des points de src au plus proche de dst (recherche dans la grille, puis exhaustive).
    EN: Maximum and mean deviation of the points of src to the closest in dst (grid search, then exhaustive)."""
    if not src or not dst: return None, None
    g = grille(dst); mx = 0; tot = 0
    for p in src:
        k = (int(p[0] // 0.5), int(p[1] // 0.5), int(p[2] // 0.5)); best = None
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for q in g.get((k[0] + dx, k[1] + dy, k[2] + dz), ()):
                        d = math.dist(p, q)
                        if best is None or d < best: best = d
        if best is None: best = min(math.dist(p, q) for q in dst)
        mx = max(mx, best); tot += best
    return mx, tot / len(src)


def zone(rel):
    cm = os.path.join(ROOT, 'build', f'loader_claims_{rel.replace("/", "_")}.json')
    ch = os.path.join(ROOT, 'build', f'loader_claims_hd_{rel.replace("/", "_")}.json')
    if not (os.path.exists(cm) and os.path.exists(ch)): return None
    M = Zone(MAC, rel, cm).objets(); H = Zone(HD, rel, ch).objets()
    libres = list(range(len(M))); res = collections.Counter(); ex = []
    fm = sum(m['nf'] for m in M); fh = sum(h['nf'] for h in H)
    for h in sorted(H, key=lambda x: -x['r']):
        if not libres: res['hd_seul'] += 1; continue
        j = min(libres, key=lambda j: math.dist(h['c'], M[j]['c']) + abs(h['r'] - M[j]['r']))
        m = M[j]
        if math.dist(h['c'], m['c']) > max(2.0, 0.5 * max(h['r'], m['r'])):
            res['hd_seul'] += 1
            ex.append(dict(genre='hd_seul', centre=[round(x, 1) for x in h['c']], rayon=round(h['r'], 1), faces=h['nf']))
            continue
        libres.remove(j)
        if h['pts'] == m['pts'] or (len(h['pts']) == len(m['pts']) and all(math.dist(a, b) < 1e-3 for a, b in zip(h['pts'], m['pts']))):
            res['identique'] += 1; continue
        a, am = dist_max(h['pts'], m['pts']); b, bm = dist_max(m['pts'], h['pts'])
        ecart = max(a or 0, b or 0)
        g = 'retouche' if ecart < SEUIL else 'refait'
        res[g] += 1
        ex.append(dict(genre=g, centre=[round(x, 1) for x in h['c']], rayon=round(h['r'], 1), faces_mac=m['nf'],
                       faces_hd=h['nf'], points_mac=m['np'], points_hd=h['np'], ecart_max=round(ecart, 2),
                       ecart_moyen=round(max(am or 0, bm or 0), 3)))
    res['mac_seul'] = len(libres)
    ex.sort(key=lambda e: -(e.get('ecart_max') or e.get('faces', 0)))
    return dict(objets_mac=len(M), objets_hd=len(H), faces_mac=fm, faces_hd=fh, classes=dict(res), exemples=ex[:12])


def main(argv):
    zs = argv
    if not zs:
        zs = []
        for d in sorted(os.listdir(HD)):
            if os.path.isdir(os.path.join(HD, d)) and os.path.exists(os.path.join(MAC, d, d + '.lvl')): zs.append(f'{d}/{d}')
    out = {}
    for rel in zs:
        try: r = zone(rel)
        except Exception as x: print(rel, 'ERREUR', x); continue
        if r is None: print(rel, 'parcours manquant'); continue
        out[rel] = r
        print(f"{rel}: objets {r['objets_mac']}→{r['objets_hd']}, faces {r['faces_mac']}→{r['faces_hd']}, {r['classes']}")
    json.dump(out, open(os.path.join(ROOT, 'build', 'hd', 'collision_diff.json'), 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
