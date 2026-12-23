#!/usr/bin/env python3
"""Écrit docs/plan_capture.md à partir de plan.json et ago_types.json.
EN: Writes docs/plan_capture.md from plan.json and ago_types.json."""
import json, os
from collections import defaultdict, Counter
HERE = os.path.dirname(os.path.abspath(__file__))
J = json.load(open(HERE + '/plan.json'))
P, STEPS, INAT, INAT_ST = J['plan'], J['steps'], J['inat'], J['inat_st']
AGO = json.load(open(HERE + '/ago_types.json'))
LV = json.load(open(os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../build/levels_for_capture.json'))))
OUT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../docs/plan_capture.md'))
ST = {'E': 'établi', 'S': 'supposé'}

by = defaultdict(list)
for r in P:
    by[r['step']].append(r)
ia_by_lv = defaultdict(list)
for r in by['IA']:
    ia_by_lv[r['ia_level']].append(r)

def fl(rs):
    return ', '.join(f"`{r['name']}`" for r in sorted(rs, key=lambda r: r['name']))

L = []
w = L.append
n_inat = sum(len(v) for k, v in by.items() if k.startswith('I-'))
n_reach = len(P) - n_inat
w('# Plan de capture des fonctions jamais capturées en jeu (2026-12-09)')
w('')
w('*[English version](en/plan_capture.md)*')
w('')
w(f'Point de départ : **{len(P)} fonctions écrites jamais capturées** après la v9. Pour chacune, le graphe '
  'd\'appels inverse a été remonté jusqu\'à un déclencheur (identifiant de l\'IA utilisé par un niveau, action de '
  'menu, événement du jeu, type d\'effet) ou jusqu\'à une raison de ne jamais être appelée dans la version Mac.')
w('')
n_e = sum(len(by[k]) for k, v in STEPS.items() if v[2] == 'E' and k in by)
n_ie = sum(len(by[k]) for k in by if k.startswith('I-') and INAT_ST[k] == 'E')
w(f'**Bilan : {n_reach} atteignables en jeu (dont une partie seulement supposée), {n_inat} inatteignables** '
  '(à vérifier au banc aléatoire ou sur cas construits). Statut : *établi* = code lu ou données relevées ; '
  '*supposé* = déduit du graphe et des noms, à confirmer par la capture. Parmi les atteignables, '
  f'{n_e} relèvent d\'étapes établies ; parmi les inatteignables, {n_ie} sont établies (IA absente des données, '
  'démo, variable jamais armée), les autres supposées.')
w('')
w('## Méthode')
w('')
w('- **Graphe d\'appels** du fragment Mac (`build/functions.tsv`, désassemblage) : appels directs `bl`/`b` ; '
  'adresses de fonctions chargées par le TOC (`lwz rX,d(r2)` vers un vecteur de transition : fonction enregistrée '
  'comme rappel) ; tables de pointeurs de fonctions dans les données (entrées situées entre une adresse chargée '
  'par le TOC et la suivante). Racines : vecteurs principal et d\'initialisation, vecteurs de transition présents '
  'dans les données et jamais chargés par le code (tables virtuelles C++ : jeu, AGO3, son).')
w('- **Tables de l\'IA comme déclencheurs** : procédures, fonctions, conditions, mots-clés (`build/ai_idmap.json`), '
  'et, relus dans les données du fragment : types de nœuds (`AI_g_a_fnEvalNode`, 0xf648, 42), opérateurs '
  '(0xf1bc, 29), champs (0xf284, 20 × {get, set}), types de champs (0xf374), types de variables de conception '
  '(0xf3b0), **méta-actions** (0xccf8, 13 × 20 octets : init, exécution). La table des méta-actions de '
  '`build/ai_idmap.json` est fausse (pas de 20 octets non respecté : identifiants 0 à 63 mêlés à des procédures '
  'de son) ; elle a été ignorée.')
w('- **Usage par niveau** : `build/ai_usage.json`, complété par un relevé des arbres de comportement (même '
  'repérage que `tools/ai_usage.py`) qui compte aussi les types de nœuds, opérateurs, méta-actions et champs, et '
  'le premier argument constant de la procédure 653 (ajout de particule : type AGO). Identifiants déjà vus '
  'exécutés : `build/ai_ids_seen*.json`.')
w('- **Remontée** : pour chaque fonction, appelants les plus proches déjà capturés (la branche qui mène à la '
  'fonction n\'a pas été prise), et identifiants de l\'IA au-dessus. Puis règles écrites à la main par groupe '
  '(conditions lues dans `src/`).')
w('- **Couverture des étapes de niveau** : gloutonne, sur les identifiants **jamais vus exécutés** quand il y en a '
  '(sinon tous). Une fonction derrière un gros aiguillage (une procédure C pour des dizaines d\'identifiants) '
  'n\'est atteinte que pour certains de ses identifiants : la liste donnée est celle des candidats, pas la preuve '
  'du bon.')
w('- Scripts (non conservés dans le projet) : `graph.py` (graphe), `usage2.py` et `ago_scan.py` (relevés dans '
  'les `.lvl`), `analyse.py` (remontée), `plan.py` (règles et affectation), `gen_doc.py` (ce document), dans le '
  'dossier temporaire de la session.')
w('')

# ------------------------------------------------------------ tableau de synthèse
# EN: ------------------------------------------------------------ summary table
w('## Synthèse')
w('')
w('| Étape | Fonctions | Statut |')
w('|---|---:|---|')
rows = []
for lv, rs in ia_by_lv.items():
    rows.append((f'IA-{lv}', f'Niveau `{lv}` (identifiants de l\'IA)' if lv != 'fix' else
                 'Situations de Rayman (`fix.lvl`, tout niveau)', len(rs), 'S'))
for k, (t, how, st) in STEPS.items():
    if by.get(k):
        rows.append((k, t, len(by[k]), st))
if by.get('IA?'):
    rows.append(('IA?', 'Variables de conception de types rares (usage non mesuré)', len(by['IA?']), 'S'))
rows.sort(key=lambda r: (-r[2]))
for code, t, n, st in rows:
    w(f'| {code} : {t} | {n} | {ST[st]} |')
w(f'| **Inatteignables** (détail plus bas) | **{n_inat}** | |')
w('')

# ------------------------------------------------------------ plan ordonné
# EN: ------------------------------------------------------------ ordered plan
w('## Plan de capture, par rendement')
w('')
w('Ordre : par nombre de fonctions couvertes (le statut de chaque étape est indiqué ; à rendement voisin, commencer par les étapes établies). Chaque étape donne '
  'l\'action, les fonctions visées et, pour les niveaux, les **identifiants de l\'IA à armer** (jamais vus '
  'exécutés, présents dans ce niveau) : armer la capture par identifiant une fois dans le niveau suffit.')
w('')
order = [r[0] for r in rows]
num = 0
for code in order:
    num += 1
    if code.startswith('IA-'):
        lv = code[3:]
        rs = ia_by_lv[lv]
        if lv == 'fix':
            w(f'### {num}. Situations de Rayman (identifiants de `fix.lvl`) — {len(rs)} fonctions (supposé)')
            w('')
            w('Ces identifiants sont dans `fix.lvl` (Rayman, menus, caméra) : présents dans tout le jeu, mais '
              'exécutés seulement dans une situation précise. Charger n\'importe quel niveau, armer par '
              'identifiant, et provoquer la situation.')
        else:
            mon = LV['monde'].get(lv, '-')
            w(f'### {num}. Niveau `{lv}` (monde {mon}) — {len(rs)} fonctions (supposé)')
            w('')
            w(f'Sauvegarde générée au niveau `{lv}` (`tools/savetool.py`), jouer le niveau en entier.')
        w('')
        grp = defaultdict(list)
        for r in rs:
            vias = sorted({r['ai'][k]['via'] for k in r['ia_ids_here']})
            grp[(', '.join(vias), ', '.join(r['ia_ids_here']))].append(r)
        ids_all = sorted({k for r in rs for k in r['ia_ids_here']}, key=lambda s: (s.split(':')[0], int(s.split(':')[1])))
        w(f'Identifiants à armer ({len(ids_all)}) : ' + ', '.join(f'`{k}`' for k in ids_all))
        w('')
        w('| Aiguillage de l\'IA | Identifiants candidats | Fonctions |')
        w('|---|---|---|')
        for (via, ids), g in sorted(grp.items(), key=lambda kv: -len(kv[1])):
            w(f'| `{via}` | {ids} | {fl(g)} |')
        w('')
        continue
    if code == 'IA?':
        rs = by['IA?']
        w(f'### {num}. Variables de conception de types rares — {len(rs)} fonctions (supposé)')
        w('')
        w('Lecture ou écriture d\'une variable de conception d\'un type donné (table 0xf3b0). Le type des variables '
          'est déclaré dans les modèles, pas dans les arbres : l\'usage par niveau n\'a pas été mesuré. Toute '
          'partie longue les rencontrera si un modèle en déclare ; sinon elles sont mortes.')
        w('')
        for r in rs:
            w(f'- `{r["name"]}` ({", ".join(r.get("ai_unmeasured", []))})')
        w('')
        continue
    t, how, st = STEPS[code]
    rs = by[code]
    w(f'### {num}. {code} — {t} — {len(rs)} fonctions ({ST[st]})')
    w('')
    w(how)
    w('')
    if code == 'M14':
        w('| Fonction | Type AGO | Niveaux où l\'IA crée ce type (constante de la procédure 653) |')
        w('|---|---|---|')
        for r in sorted(rs, key=lambda r: r['name']):
            if 'ago_type' in r:
                lv = r['levels']
                w(f"| `{r['name']}` | {r['ago_type']} | {', '.join(lv) if lv else '— (' + r.get('note', '') + ')'} |")
        w('')
        rest = [r for r in rs if 'ago_type' not in r]
        w('Autres (types AGO2 enregistrés par `AGO2_vFirstInitAndRegisterAGO2Types` : feuilles 7, abeilles 8, '
          'feu 9, mur de feu 10/13, anneaux 11/12, champ de force 15, glace 16, cylindre 17, pluie près de la caméra '
          '19 ; créés par `AGO_vAddParticleContd` (types AGO traités hors de l\'aiguillage principal), correspondance '
          'type AGO → type AGO2 non établie ; et affichages des parties) : ' + fl(rest))
        w('')
        continue
    ai_rs = [r for r in rs if r.get('ia_ids_here')]
    w('Fonctions : ' + fl(rs))
    w('')
    if ai_rs:
        ids = sorted({k for r in ai_rs for k in r['ia_ids_here']})
        w('Identifiants de l\'IA à armer (dans `fix.lvl`) : ' + ', '.join(f'`{k}`' for k in ids))
        w('')

# ------------------------------------------------------------ inatteignables
# EN: ------------------------------------------------------------ unreachable
w('## Inatteignables en jeu')
w('')
w('Ces fonctions ne seront vérifiables qu\'au banc aléatoire ou sur états construits.')
w('')
w('| Raison | Fonctions | Statut |')
w('|---|---:|---|')
for k in sorted((k for k in by if k.startswith('I-')), key=lambda k: -len(by[k])):
    w(f'| {k} : {INAT[k]} | {len(by[k])} | {ST[INAT_ST[k]]} |')
w('')
for k in sorted((k for k in by if k.startswith('I-')), key=lambda k: -len(by[k])):
    w(f'### {k} ({len(by[k])})')
    w('')
    w(INAT[k] + '.')
    w('')
    if k == 'I-IA':
        sub = defaultdict(list)
        for r in by[k]:
            ids = sorted((r.get('ai') or {}).keys()) or ['—']
            sub[r['file'].split('/')[0]].append(r)
        w('Identifiants en cause (relevé des arbres, Mac et PC) : mots-clés 18 (`EngineGoto`), 22, 27, 31, 32, '
          '34 à 36 (`While`) ; champs 4 à 6, 8 à 10, 18, 19 ; méta-actions 3 à 12 (`WaitEndOfAction`, '
          '`WaitEndOfAnim`, toutes les `CamCine…`) ; types de nœuds 6, 7 (macros), 8 (fin d\'arbre, jamais évaluée), 15, 19, 21, 26, 33, 35, 36, 38 '
          '(vecteur constant, DsgVarId, LipsSynchro, SOLinks, matériau de jeu, générateur de particules, '
          'couleur, lumière) ; procédures et fonctions des caméras « mario / strafe / back », des liens (`LNK_`), '
          'des textes formatés, des lumières de perso. Fiabilité du relevé : 228 des 231 fonctions de l\'IA '
          'capturées y sont retrouvées.')
        w('')
    if k == 'I-NEVERSET':
        w('`GAM_g_bReInitDynamicActorsAtChange` (0x16ba64) n\'est chargée que par `GAM_fn_vAskToChangeLevel`, qui '
          'la remet à 0 : jamais vraie. `GAM_fn_hGetSubMapPosition` : changement de sous-carte (« niveau$n$p ») '
          'dans le même niveau ; aucune chaîne de ce format dans les `.lvl` (supposé).')
        w('')
    if k == 'I-DEMO':
        w('Seul chemin : `DEMO_fn_bUpdateDynamicHierarchy` / `DEMO_fn_vReadAndTreatAllExtendedFlag` (lecture '
          'd\'une démo enregistrée). Voir `docs/couverture_captures.md`.')
        w('')
    w(fl(by[k]))
    w('')

w('## Annexe : types de particules rares par niveau')
w('')
w('Premier argument constant de la procédure 653 (`AGO_vAddParticle`) dans les arbres de comportement ; types '
  'utilisés dans 6 niveaux au plus (les types ≥ 10000 sont des AGO3 : type − 10000). Pour les fonctions AGO2 '
  'et les types sans `CreateTypeN` écrit, jouer en priorité ces niveaux.')
w('')
w('| Type | Niveaux |')
w('|---:|---|')
for k in sorted(AGO, key=lambda s: (s.split(':')[0], s.split(':')[1].rjust(8))):
    p, t = k.split(':')
    if p != '653' or not t.isdigit() or len(AGO[k]) > 6:
        continue
    w(f'| {t} | {", ".join(sorted(AGO[k]))} |')
w('')
w('## Limites et suites')
w('')
w('- Les étapes « supposé » reposent sur le graphe et les noms : une étape qui ne capture rien est une '
  'information (fonction probablement morte) à reporter ici.')
w('- Aiguillages de l\'IA : seule la lecture du cas C (`case`/`eProcId ==`) dit quel identifiant mène à quelle '
  'fonction ; la liste de candidats peut contenir des identifiants qui n\'y mènent pas.')
w('- Capture par identifiant : la plupart des fonctions des étapes IA sont derrière des aiguillages déjà capturés '
  '(2 instantanés au plus) ; armer par identifiant (et non par fonction) est indispensable.')
w('- Types de particules ≥ 1000 et types AGO2 : la correspondance passe par `AGO_vAddParticleContd` (non '
  'décompilée) ; la relever donnerait les niveaux exacts des 30 fonctions AGO2.')
w('- Variables de conception (`IA?`) : relever les types déclarés par les modèles de chaque niveau.')
w('')
open(OUT, 'w').write('\n'.join(L) + '\n')
print(OUT, len(L), 'lignes')
