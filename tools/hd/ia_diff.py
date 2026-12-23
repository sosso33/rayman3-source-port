"""ia_diff.py : nature des retouches d'IA de Rayman 3 HD par rapport au Mac (mesure 3 du plan, §4.5).

Comportements (règles, réflexes, ordonnanceur) appariés par tools/hd/noms.py (modèles dans l'ordre des décalages,
noms HD des comportements). Chaque arbre est comparé nœud par nœud, VALEURS comprises :
  - identifiants (mot-clé, condition, opérateur, fonction, procédure, méta-action, champ) : procédures HD ≥ 98
    ramenées à la numérotation Mac (−1) ; procédures HD 97, 877, 878 et fonction HD 451 marquées « HD » ;
  - constantes entières et réelles, masques, couleurs, boutons, variables de conception : valeur gardée ;
  - références (perso, action, comportement, texte, son…) : adresses propres à chaque version, comparées par genre.
Classement d'un comportement différent : « succès seulement » (identique une fois retirés les appels HD 877/878/97 et
leurs arguments) ou « autre retouche » (écart montré, noms des fonctions C du jeu d'après les tables de src/ai/ai.c).

  ia_diff.py                → build/hd/ia_diff.json et résumé (toutes les zones communes)
  ia_diff.py intro_10/intro_10

EN: ia_diff.py: nature of the AI touch-ups of Rayman 3 HD compared with the Mac (measure 3 of the plan, §4.5).

Behaviors (rules, reflexes, scheduler) matched by tools/hd/noms.py (models in offset order, HD names of the
behaviors). Each tree is compared node by node, VALUES included:
  - identifiers (keyword, condition, operator, function, procedure, meta-action, field): HD procedures ≥ 98
    mapped back to the Mac numbering (−1); HD procedures 97, 877, 878 and HD function 451 marked "HD";
  - integer and float constants, masks, colors, buttons, design variables: value kept;
  - references (perso, action, behavior, text, sound…): addresses specific to each version, compared by kind.
Classification of a differing behavior: "achievements only" (identical once the HD 877/878/97 calls and their
arguments are removed) or "other touch-up" (difference shown, names of the game's C functions from the tables
of src/ai/ai.c).

  ia_diff.py                → build/hd/ia_diff.json and summary (all common areas)
  ia_diff.py intro_10/intro_10
"""
import collections, difflib, json, os, re, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import noms  # noqa: E402
import dbg  # noqa: E402

# copie Xbox 360 (fichiers intacts ; la copie PS3 a la fin de chaque fichier abîmée)
# EN: Xbox 360 copy (intact files; the PS3 copy has the end of each file damaged)
dbg.HD = os.environ.get('R3_HD_DATA', os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../RaymanXBLA_Extracted/GAMEDATABIN')))

ROOT = noms.ROOT
GENRE = {0: 'K', 1: 'C', 2: 'O', 3: 'F', 4: 'P', 5: 'M', 9: 'fld'}
VALEUR = {10: 'dsg', 11: 'dsg', 12: 'int', 13: 'real', 17: 'mask', 19: 'dsgid', 36: 'color'}
REF = {14: 'btn', 15: 'vec', 16: 'vec', 18: 'module', 20: 'str', 21: 'lips', 22: 'family', 23: 'perso', 24: 'action', 25: 'so',
       26: 'solinks', 27: 'wp', 28: 'text', 29: 'comport', 30: 'module', 31: 'sound', 32: 'objtable', 33: 'gamemat',
       34: 'vismat', 35: 'partgen', 37: 'model', 38: 'light', 39: 'caps', 40: 'graph', 41: 'macro', 6: 'macro(',
       7: 'macro)'}
PROC_HD = {97, 877, 878}


def tables_ai():
    """{genre: [nom de la fonction C par identifiant]} d'après les tables de src/ai/ai.c.
    EN: {kind: [C function name per identifier]} from the tables of src/ai/ai.c."""
    src = open(os.path.join(ROOT, 'src', 'ai', 'ai.c')).read()
    out = {}
    for g, nom in (('C', 'Condition'), ('F', 'Function'), ('P', 'Procedure')):
        m = re.search(r'AI_g_a_st%sTable\[\d+\] = \{(.*?)\};' % nom, src)
        if m: out[g] = re.findall(r'r3n_(\w+)', m.group(1))
    return out


TAB = tables_ai()


def noeuds(z, tree):
    """Nœuds (param, profondeur, type) de l'arbre pointé en tree (tdstTreeInterpret : tableau de nœuds en +0).
    EN: Nodes (param, depth, type) of the tree pointed to in tree (tdstTreeInterpret: node array at +0)."""
    if tree is None: return None
    n = z.p(tree)
    if n is None: return ('ext',)
    r = []
    while n + 8 <= len(z.a) and len(r) < 20000:
        p, _, d, t = struct.unpack_from('>iHBB', z.a, n)
        r.append((p, d, t))
        if t == noms.END_TREE: break
        n += 8
    return r


def jeton(p, d, t, hd):
    if t in GENRE:
        g = GENRE[t]
        if g == 'P' and hd:
            if p in PROC_HD: return (d, f'P:HD{p}')
            if p > 97: p -= 1
        if g == 'F' and hd and p == 451: return (d, 'F:HD451')
        return (d, f'{g}:{p}')
    if t in VALEUR:
        if t == 13: return (d, 'real:%g' % struct.unpack('>f', struct.pack('>i', p))[0])
        return (d, f'{VALEUR[t]}:{p}')
    return (d, REF.get(t, f'type{t}'))


def norm(nds, hd):
    if nds is None or nds == ('ext',): return nds
    return [jeton(p, d, t, hd) for p, d, t in nds]


def sans_succes(js):
    """Retire les appels HD (procédures 97/877/878) et leurs arguments (nœuds plus profonds qui suivent).
    EN: Removes the HD calls (procedures 97/877/878) and their arguments (deeper nodes that follow)."""
    out = []; skip = None
    for d, s in js:
        if skip is not None:
            if d > skip: continue
            skip = None
        if s.startswith('P:HD'): skip = d; continue
        out.append((d, s))
    return out


def lisible(s):
    g, _, v = s.partition(':')
    if g in TAB and v.isdigit() and int(v) < len(TAB[g]): return f'{s}({TAB[g][int(v)]})'
    return s


def comports(z, m, taille, dec):
    """[(décalage, ordonnanceur, [règles])] des comportements d'un modèle (règles puis réflexes).
    EN: [(offset, scheduler, [rules])] of the behaviors of a model (rules then reflexes)."""
    out = []
    for k in (0, 4):
        for c in noms.script_comports(z, z.p(m + k), taille):
            rules, sched, nb = z.p(c + dec), z.p(c + dec + 4), z.a[c + dec + 8]
            out.append((c, noeuds(z, sched), [noeuds(z, rules + 4 * i) if rules is not None else None for i in range(nb)]))
    return out


def zone(rel):
    hd, mac = noms.cote_hd(rel), noms.cote_mac(rel)
    zh, zm = hd['z'], mac['z']
    g = dbg.Dbg(os.path.join(dbg.HD, rel + '.dbg'))
    TC = {n: t for n, t, _ in g.types}['eST_Comport']
    gros = lambda md: (len(md['regles']), len(md['reflexes']))
    fin = lambda md: (tuple(s for _, s in md['regles']), tuple(s for _, s in md['reflexes']))
    paires, hseuls, mseuls = noms.apparier(hd['modeles'], mac['modeles'], gros, fin)
    res = dict(comportements=0, identiques=0, succes_seulement=0, autres=[], appels_succes=[],
               modeles_hd_seuls=[noms.nom_modele(h) for h in hseuls], modeles_mac_seuls=len(mseuls))
    for h, m, _ in paires:
        ch = comports(zh, h['hd'], TC, 256); cm = comports(zm, m['mac'], 12, 0)
        nomsc = [n for n, _ in h['regles']] + [n for n, _ in h['reflexes']]
        for i, ((c1, s1, r1), (c2, s2, r2)) in enumerate(zip(ch, cm)):
            nomc = nomsc[i] if i < len(nomsc) else '?'
            res['comportements'] += 1
            a = [norm(s1, True)] + [norm(x, True) for x in r1]
            b = [norm(s2, False)] + [norm(x, False) for x in r2]
            for k, t in enumerate(a):           # appels de succès : arguments | EN: achievement calls: arguments
                if not isinstance(t, list): continue
                for j, (d, s) in enumerate(t):
                    if s.startswith('P:HD'):
                        args = []
                        for d2, s2_ in t[j + 1:]:
                            if d2 <= d: break
                            args.append(s2_)
                        res['appels_succes'].append(dict(modele=noms.nom_modele(h), comportement=nomc, proc=s, args=args))
            if a == b: res['identiques'] += 1; continue
            a2 = [sans_succes(t) if isinstance(t, list) else t for t in a]
            if a2 == b: res['succes_seulement'] += 1; continue
            ecarts = []
            for k, (t1, t2) in enumerate(zip(a2, b)):
                if t1 == t2: continue
                if not isinstance(t1, list) or not isinstance(t2, list):
                    ecarts.append(dict(arbre=k, note='arbre absent ou externe')); continue
                x = [s for _, s in t1]; y = [s for _, s in t2]
                sm = difflib.SequenceMatcher(None, y, x, autojunk=False)
                ops = [(op, [lisible(s) for s in y[i1:i2]][:8], [lisible(s) for s in x[j1:j2]][:8])
                       for op, i1, i2, j1, j2 in sm.get_opcodes() if op != 'equal']
                ecarts.append(dict(arbre='ordonnanceur' if k == 0 else f'règle {k}', mac=len(y), hd=len(x), ops=ops[:6]))
            if len(a2) != len(b): ecarts.append(dict(note=f'nombre de règles HD {len(a2) - 1} / Mac {len(b) - 1}'))
            res['autres'].append(dict(modele=noms.nom_modele(h), comportement=nomc, ecarts=ecarts))
    return res


def main(argv):
    zs = argv or [z for z in noms.zones_communes()]
    tout = {}
    for rel in zs:
        try: tout[rel] = zone(rel)
        except Exception as x: tout[rel] = dict(erreur=str(x)); print(rel, 'ERREUR', x); continue
        r = tout[rel]
        print(f"{rel}: {r['comportements']} comportements, identiques {r['identiques']}, succès seulement "
              f"{r['succes_seulement']}, autres {len(r['autres'])}, modèles HD seuls {r['modeles_hd_seuls']}")
    os.makedirs(os.path.join(ROOT, 'build', 'hd'), exist_ok=True)
    json.dump(tout, open(os.path.join(ROOT, 'build', 'hd', 'ia_diff.json'), 'w'), indent=1, ensure_ascii=False)
    tot = collections.Counter()
    for r in tout.values():
        for k in ('comportements', 'identiques', 'succes_seulement'): tot[k] += r.get(k, 0)
        tot['autres'] += len(r.get('autres', []))
    print('TOTAL', dict(tot))


if __name__ == '__main__':
    main(sys.argv[1:])
