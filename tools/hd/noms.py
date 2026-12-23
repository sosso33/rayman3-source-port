"""Noms de la version HD (PS3) reportés sur les données Mac : comportements (règles et réflexes) par modèle d'IA,
états et familles, animations, secteurs, cinématiques. Voir docs/format_dbg_hd.md.

Les .lvl HD (gros-boutistes, 32 bits) sont une version « mise au point » des mêmes données : mêmes structures que
le Mac, plus des tampons de noms dans quelques types (tdstState +0 char[80], tdstComport +0 char[256], tdstAnim3d
+0 char[80], SECT_tdstSector +133 char[255] à la place de aAlign85, CINE_tdstCine_ +32 char[256]). Le .dbg HD
(tools/hd/dbg.py) donne le type et la taille de chaque allocation HD, donc les instances de ces types.

Correspondance HD → Mac (les décalages diffèrent : ordre d'allocation et tailles différents) :
  - modèles d'IA : signature = arbres de chaque comportement (schedule et règles : suite (profondeur, type) des
    nœuds), règles et réflexes ; appariement exact, unique ;
  - familles : suite des états (nombre de transitions, images et canaux de l'animation) ; états appariés dans
    l'ordre de la liste, animations par l'état ;
  - secteurs : boîte englobante (stMinPoint, stMaxPoint) ;
  - cinématiques : nom (déjà présent sur Mac, szName[32]) et nombre d'acteurs.
Côté Mac, les instances viennent de build/loader_claims_<zone>.json (walk.py) : cibles typées des pointeurs relogés
de la zone. Chaque appariement est vérifié ; ce qui n'est pas apparié est compté, jamais deviné.

  noms.py intro_10/intro_10        → build/hd/noms_intro_10_intro_10.json (+ résumé)
  noms.py --tout                   → toutes les zones présentes sur les deux versions ; build/hd/noms_resume.json

EN: Names of the HD version (PS3) carried over to the Mac data: behaviors (rules and reflexes) per AI model,
states and families, animations, sectors, cinematics. See docs/format_dbg_hd.md.

The HD .lvl (big-endian, 32 bits) are a "debug" version of the same data: same structures as the Mac, plus
name buffers in a few types (tdstState +0 char[80], tdstComport +0 char[256], tdstAnim3d +0 char[80],
SECT_tdstSector +133 char[255] in place of aAlign85, CINE_tdstCine_ +32 char[256]). The HD .dbg
(tools/hd/dbg.py) gives the type and size of each HD allocation, hence the instances of these types.

HD → Mac mapping (offsets differ: different allocation order and sizes):
  - AI models: signature = trees of each behavior (schedule and rules: (depth, type) sequence of the nodes),
    rules and reflexes; exact, unique matching;
  - families: sequence of states (number of transitions, frames and channels of the animation); states matched
    in list order, animations via the state;
  - sectors: bounding box (stMinPoint, stMaxPoint);
  - cinematics: name (already present on Mac, szName[32]) and number of actors.
On the Mac side, instances come from build/loader_claims_<zone>.json (walk.py): typed targets of the relocated
pointers of the area. Each match is checked; what is not matched is counted, never guessed.

  noms.py intro_10/intro_10        → build/hd/noms_intro_10_intro_10.json (+ summary)
  noms.py --tout                   → all areas present in both versions; build/hd/noms_resume.json
"""
import sys, os, json, struct, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dbg

R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
MAC = R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
BUILD = os.path.join(ROOT, 'build')
OUT = os.path.join(BUILD, 'hd')
END_TREE = 8          # AI_C_ucNodeTypeEndTree


def zone_id(rel):
    return 0 if rel == 'fix' else 2 if os.path.basename(rel) == 'transit' else 1


def cstr(b):
    return b.split(b'\0')[0].decode('latin1')


class Zone:
    """Zone .lvl (sans le premier mot) et table des pointeurs internes {décalage: zone cible}.
    EN: .lvl area (without the first word) and table of internal pointers {offset: target area}."""
    def __init__(self, base, rel):
        lv = open(os.path.join(base, rel + '.lvl'), 'rb').read()
        self.a = lv[4:]
        self.id = zone_id(rel)
        self.ptr = {}
        p = os.path.join(base, rel + '.ptr')
        if os.path.exists(p):
            pt = open(p, 'rb').read()
            n = struct.unpack('>I', pt[:4])[0]
            for t, o in struct.iter_unpack('>II', pt[4:4 + 8 * n]):
                self.ptr[o] = t

    def w(self, o):
        return struct.unpack_from('>I', self.a, o)[0]

    def h(self, o):
        return struct.unpack_from('>H', self.a, o)[0]

    def p(self, o):
        """Pointeur interne de la zone à o, sinon None (nul, autre zone).
        EN: Internal pointer of the area at o, else None (null, other area)."""
        v = self.w(o)
        return v if v and self.ptr.get(o) == self.id and v < len(self.a) else None


def tree_sig(z, tree):
    """Suite (profondeur, type) des nœuds d'un tdstTreeInterpret (pointeur sur le tableau de nœuds en +0).
    EN: (depth, type) sequence of the nodes of a tdstTreeInterpret (pointer to the node array at +0)."""
    if tree is None:
        return None
    n = z.p(tree)
    if n is None:
        return ('ext',)
    r = []
    while n + 8 <= len(z.a) and len(r) < 20000:
        d, t = z.a[n + 6], z.a[n + 7]
        r.append((d, t))
        if t == END_TREE:
            break
        n += 8
    return tuple(r)


def comport_sig(z, c, dec):
    """dec = décalage des champs Mac dans la structure (HD : 256).
    EN: dec = offset of the Mac fields within the structure (HD: 256)."""
    rules, sched, nb = z.p(c + dec), z.p(c + dec + 4), z.a[c + dec + 8]
    return (tree_sig(z, sched), tuple(tree_sig(z, rules + 4 * i) if rules is not None else None for i in range(nb)))


def script_comports(z, s, taille):
    """tdstScriptAI s → [(décalage du comportement)]. | EN: tdstScriptAI s → [(behavior offset)]."""
    if s is None:
        return []
    d, n = z.p(s), z.w(s + 4)
    if d is None or n > 1000:
        return []
    return [d + taille * i for i in range(n)]


# ---------------------------------------------------------------------------------------------------------------
def cote_hd(rel):
    g = dbg.Dbg(os.path.join(dbg.HD, rel + '.dbg'))
    z = Zone(dbg.HD, rel)
    idx = {n: i for i, (n, _, _) in enumerate(g.types)}
    inst = lambda t: sorted(o for o, c in g.par_type[idx[t]] if o)
    tl = {n: t for n, t, _ in g.types}
    r = {'modeles': [], 'familles': [], 'secteurs': [], 'cines': [], 'z': z}
    TC = tl['eST_Comport']
    for m in inst('eST_AIModel'):
        md = {'hd': m, 'regles': [], 'reflexes': []}
        for k, cle in ((0, 'regles'), (4, 'reflexes')):
            for c in script_comports(z, z.p(m + k), TC):
                md[cle].append((cstr(z.a[c:c + 256]), comport_sig(z, c, 256)))
        r['modeles'].append(md)
    TS = tl['eST_State']
    for f in inst('eST_Family'):
        etats = []
        s = z.p(f + 16)
        while s is not None and len(etats) < 5000:
            an = z.p(s + 80 + 4)
            anom, asig = (cstr(z.a[an:an + 80]), (z.h(an + 80), z.a[an + 83])) if an is not None else (None, None)
            etats.append({'nom': cstr(z.a[s:s + 80]), 'anim': anom,
                          'sig': (z.w(s + 80 + 16), asig)})
            s = z.p(s + 80)
        r['familles'].append({'hd': f, 'etats': etats, 'nb': z.w(f + 24)})
    for s in inst('eST_Sector'):
        r['secteurs'].append({'hd': s, 'nom': cstr(z.a[s + 133:s + 388]), 'boite': z.a[s + 96:s + 120]})
    for c in inst('eST_Cine'):
        r['cines'].append({'hd': c, 'nom': cstr(z.a[c + 32:c + 288]), 'acteurs': z.w(c + 8)})
    return r


def cote_mac(rel):
    z = Zone(MAC, rel)
    cl = json.load(open(os.path.join(BUILD, f'loader_claims_{rel.replace("/", "_")}.json')))['claim']
    cibles = collections.defaultdict(set)
    for s, v in cl.items():
        s = int(s)
        if v[0] == 'typé':
            t = z.p(s)
            if t is not None:
                cibles[v[2]].add(t)
    r = {'modeles': [], 'familles': [], 'secteurs': [], 'cines': [], 'z': z}
    for m in sorted(cibles['struct AI_tdstAIModel']):
        md = {'mac': m, 'regles': [], 'reflexes': []}
        for k, cle in ((0, 'regles'), (4, 'reflexes')):
            for c in script_comports(z, z.p(m + k), 12):
                md[cle].append((c, comport_sig(z, c, 0)))
        r['modeles'].append(md)
    for f in sorted(cibles['struct tdstFamilyList']):
        etats = []
        s = z.p(f + 16)
        while s is not None and len(etats) < 5000:
            an = z.p(s + 4)
            etats.append({'mac': s, 'anim': an,
                          'sig': (z.w(s + 16), (z.h(an), z.a[an + 3]) if an is not None else None)})
            s = z.p(s)
        r['familles'].append({'mac': f, 'etats': etats, 'nb': z.w(f + 24)})
    for s in sorted(cibles['struct SECT_tdstSector']):
        r['secteurs'].append({'mac': s, 'boite': z.a[s + 96:s + 120]})
    for c in sorted(cibles['struct CINE_tdstCine_']):
        r['cines'].append({'mac': c, 'nom': cstr(z.a[c + 32:c + 64]), 'acteurs': z.w(c + 8)})
    return r


def apparier(hd, mac, grossiere, fine):
    """Appariement dans l'ORDRE DES DÉCALAGES (conservé entre HD et Mac pour les modèles, familles, secteurs,
    cinématiques : vérifié) : alignement des suites de clés grossières (difflib), puis contrôle de la clé fine.
    → [(h, m, identique)], HD seuls, Mac seuls.

    EN: Matching in OFFSET ORDER (preserved between HD and Mac for models, families, sectors, cinematics: verified):
    alignment of the sequences of coarse keys (difflib), then check of the fine key.
    → [(h, m, identical)], HD only, Mac only."""
    from difflib import SequenceMatcher
    kh, km = [grossiere(h) for h in hd], [grossiere(m) for m in mac]
    sm = SequenceMatcher(None, kh, km, autojunk=False)
    paires = []
    for bl in sm.get_matching_blocks():
        for i in range(bl.size):
            h, m = hd[bl.a + i], mac[bl.b + i]
            paires.append((h, m, fine(h) == fine(m)))
    vh = {id(h) for h, _, _ in paires}
    vm = {id(m) for _, m, _ in paires}
    return paires, [h for h in hd if id(h) not in vh], [m for m in mac if id(m) not in vm]


def nom_modele(md):
    """Nom du modèle d'après le chemin du .rul (« Famille\\Modèle\\Modèle.rul^… »).
    EN: Model name from the path of the .rul ("Family\\Model\\Model.rul^…")."""
    for nom, _ in md['regles'] + md['reflexes']:
        if '\\' in nom:
            return nom.split('^')[0].rsplit('\\', 2)[-2] if nom.count('\\') >= 2 else nom.split('\\')[0]
    return None


def court(nom):
    """« Fam\\Mod\\Mod.rul^CreateIntelligence^CreateComport:X » → (X, extension du fichier : rul ou rfx).
    EN: "Fam\\Mod\\Mod.rul^CreateIntelligence^CreateComport:X" → (X, file extension: rul or rfx)."""
    if '^' not in nom:
        return nom, None
    parts = nom.split('^')
    return parts[-1].partition(':')[2] or parts[-1], parts[0].rsplit('.', 1)[-1]     # genre : rul ou rfx | EN: kind: rul or rfx


def boite_proche(a, b):
    fa, fb = struct.unpack('>6f', a), struct.unpack('>6f', b)
    return all(abs(x - y) <= 0.01 * max(abs(x), abs(y)) + 0.5 for x, y in zip(fa, fb))


def traiter(rel):
    hd, mac = cote_hd(rel), cote_mac(rel)
    out = {'zone': rel, 'modeles': {}, 'comportements': {}, 'familles': {}, 'etats': {}, 'animations': {},
           'secteurs': {}, 'cines': {}}
    st = {}
    gros_m = lambda md: (len(md['regles']), len(md['reflexes']))
    fin_m = lambda md: (tuple(s for _, s in md['regles']), tuple(s for _, s in md['reflexes']))
    p, nh, nm = apparier(hd['modeles'], mac['modeles'], gros_m, fin_m)
    st['modeles'] = dict(hd=len(hd['modeles']), mac=len(mac['modeles']), apparies=len(p),
                         arbres_identiques=sum(1 for *_, i in p if i), hd_seuls=len(nh), mac_seuls=len(nm))
    nc = nci = 0
    for h, m, ident in p:
        nmod = nom_modele(h)
        out['modeles'][hex(m['mac'])] = {'nom': nmod, 'hd': hex(h['hd']), 'regles': len(h['regles']),
                                         'reflexes': len(h['reflexes']), 'arbres_identiques': ident}
        for cle in ('regles', 'reflexes'):
            for i, ((nom, sh), (cm, sm_)) in enumerate(zip(h[cle], m[cle])):
                n, genre = court(nom)
                out['comportements'][hex(cm)] = {'nom': n, 'modele': nmod, 'liste': cle, 'indice': i,
                                                  'genre': genre, 'arbre_identique': sh == sm_}
                nc += 1
                nci += sh == sm_
    st['comportements'] = dict(nommes=nc, arbre_identique=nci)
    gros_f = lambda f: len(f['etats'])
    fin_f = lambda f: tuple(e['sig'] for e in f['etats'])
    p, nh, nm = apparier(hd['familles'], mac['familles'], gros_f, fin_f)
    st['familles'] = dict(hd=len(hd['familles']), mac=len(mac['familles']), apparies=len(p),
                          identiques=sum(1 for *_, i in p if i), hd_seuls=len(nh), mac_seuls=len(nm))
    ne = nei = 0
    for h, m, ident in p:
        fam = h['etats'][0]['nom'].split(' - ')[0] if h['etats'] else None
        out['familles'][hex(m['mac'])] = {'nom': fam, 'hd': hex(h['hd']), 'etats': len(h['etats']),
                                          'identique': ident}
        for i, (eh, em) in enumerate(zip(h['etats'], m['etats'])):
            out['etats'][hex(em['mac'])] = {'nom': eh['nom'], 'famille': fam, 'indice': i,
                                            'identique': eh['sig'] == em['sig']}
            ne += 1
            nei += eh['sig'] == em['sig']
            if em['anim'] is not None and eh['anim'] and eh['sig'][1] == em['sig'][1]:
                out['animations'][hex(em['anim'])] = eh['anim']
    st['etats'] = dict(nommes=ne, identiques=nei)
    st['animations'] = len(out['animations'])
    p, nh, nm = apparier(hd['secteurs'], mac['secteurs'], lambda s: 0, lambda s: s['boite'])
    # même nombre : appariement dans l'ordre (vérifié : boîtes égales ou proches pour presque tous) ; sinon, seuls
    # les secteurs aux boîtes proches
    # EN: same number: matching in order (verified: boxes equal or close for almost all); otherwise, only the sectors
    # with close boxes
    if len(hd['secteurs']) != len(mac['secteurs']):
        p = [(h, m, i) for h, m, i in p if boite_proche(h['boite'], m['boite'])]
    st['secteurs'] = dict(hd=len(hd['secteurs']), mac=len(mac['secteurs']), apparies=len(p),
                          boites_proches=sum(1 for h, m, _ in p if boite_proche(h['boite'], m['boite'])))
    for h, m, _ in p:
        out['secteurs'][hex(m['mac'])] = {'nom': h['nom'].split('Sector:')[-1], 'complet': h['nom'],
                                          'boite_proche': boite_proche(h['boite'], m['boite'])}
    p, nh, nm = apparier(hd['cines'], mac['cines'], lambda c: c['nom'][:31], lambda c: c['acteurs'])
    st['cines'] = dict(hd=len(hd['cines']), mac=len(mac['cines']), apparies=len(p))
    for h, m, ident in p:
        out['cines'][hex(m['mac'])] = {'nom': h['nom'], 'acteurs': h['acteurs'], 'acteurs_identiques': ident}
    out['stats'] = st
    return out


def zones_communes():
    r = []
    if os.path.exists(os.path.join(MAC, 'fix.lvl')):
        r.append('fix')
    for d in sorted(os.listdir(dbg.HD)):
        p = os.path.join(dbg.HD, d)
        if not os.path.isdir(p):
            continue
        for f in sorted(os.listdir(p)):
            if f.endswith('.dbg') and not f.startswith('._'):
                rel = f'{d}/{f[:-4]}'
                if os.path.exists(os.path.join(MAC, rel + '.lvl')) and \
                   os.path.exists(os.path.join(BUILD, f'loader_claims_{rel.replace("/", "_")}.json')):
                    r.append(rel)
    return r


def main(a):
    os.makedirs(OUT, exist_ok=True)
    zs = zones_communes() if '--tout' in a else [x for x in a if not x.startswith('--')]
    resume = {}
    for rel in zs:
        try:
            o = traiter(rel)
        except FileNotFoundError as e:
            print(f'{rel}: absent ({e.filename})')
            continue
        json.dump(o, open(os.path.join(OUT, f'noms_{rel.replace("/", "_")}.json'), 'w'), indent=1,
                  ensure_ascii=False)
        resume[rel] = o['stats']
        s = o['stats']
        m, f = s['modeles'], s['familles']
        print(f"{rel:24} modèles {m['apparies']}/{m['hd']}h/{m['mac']}m ({m['arbres_identiques']} id.) "
              f"comp. {s['comportements']['nommes']} ({s['comportements']['arbre_identique']} id.) "
              f"familles {f['apparies']}/{f['hd']}h/{f['mac']}m ({f['identiques']} id.) "
              f"états {s['etats']['nommes']} ({s['etats']['identiques']} id.) anims {s['animations']} "
              f"secteurs {s['secteurs']['apparies']}/{s['secteurs']['hd']}h/{s['secteurs']['mac']}m ({s['secteurs']['boites_proches']} b.) "
              f"cinés {s['cines']['apparies']}/{s['cines']['hd']}h/{s['cines']['mac']}m")
    if '--tout' in a:
        json.dump(resume, open(os.path.join(OUT, 'noms_resume.json'), 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
