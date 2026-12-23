#!/usr/bin/env python3
"""niveaux_hd.py : jeu de niveaux complet de Rayman 3 HD (Xbox 360) converti en disposition Mac, pour les packs.

Un niveau HD pointe dans le fixe HD : le jeu de niveaux se prend en entier (fixe compris), jamais mélangé avec les
niveaux du Mac. Pour chaque niveau :
  1. parcours typé HD (tools/loader/walk.py --hd) du niveau et de sa transition (le fixe une seule fois) ;
  2. conversion en disposition Mac gros-boutiste (tools/loader/hd_to_mac.py : dispositions, répertoire du fixe,
     identifiants d'IA, nombres de l'octree, décalages des sons ; docs/plan_ameliorations.md §4.5) ;
  3. contrôle facultatif : relecture par translate.py (0 erreur attendue).
Le résultat (dossier GAMEDATABIN de disposition Mac) passe ensuite par tools/pack/niveaux.py comme les niveaux du Mac,
pour l'ordre des octets voulu.

Mesures du 14 décembre 2026 (59 niveaux) : tous convertis et relus sans erreur ; 7 niveaux essayés en jeu (Intro_10,
Snipe_00, Fact_22, Knaar_60, Tower_40, Sk8_00, Moor_19) : 40 s sans plantage, rendu juste. Limites : textes du menu
et des niveaux illisibles (polices et poignées de textes du fixe HD), pas d'ombre portée des personnages (listes
d'arêtes absentes), procédures de succès de la HD vides, 64 textures propres à la HD absentes des archives du Mac
(menus, galerie d'art, 4 textures de niveaux).

  niveaux_hd.py HD_GAMEDATABIN SORTIE [--niveaux=a,b] [--jobs=N] [--verifier]

EN: niveaux_hd.py: complete level set of Rayman 3 HD (Xbox 360) converted to Mac layout, for the packs.

An HD level points into the HD fix: the level set is taken as a whole (fix included), never mixed with the Mac
levels. For each level:
  1. typed HD traversal (tools/loader/walk.py --hd) of the level and its transition (the fix only once);
  2. conversion to big-endian Mac layout (tools/loader/hd_to_mac.py: layouts, fix directory, AI identifiers,
     octree counts, sound offsets; docs/plan_ameliorations.md §4.5);
  3. optional check: rereading by translate.py (0 errors expected).
The result (GAMEDATABIN folder with Mac layout) then goes through tools/pack/niveaux.py like the Mac levels,
for the desired byte order.

Measurements of December 14, 2026 (59 levels): all converted and reread without error; 7 levels tried in game
(Intro_10, Snipe_00, Fact_22, Knaar_60, Tower_40, Sk8_00, Moor_19): 40 s without crash, correct rendering.
Limits: menu and level texts unreadable (fonts and text handles of the HD fix), no cast shadow for persos
(edge lists absent), HD achievement procedures empty, 64 HD-specific textures absent from the Mac archives
(menus, art gallery, 4 level textures).

  niveaux_hd.py HD_GAMEDATABIN OUTPUT [--niveaux=a,b] [--jobs=N] [--verifier]
"""
import concurrent.futures as cf, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
WALK = os.path.join(ROOT, 'tools', 'loader', 'walk.py')
H2M = os.path.join(ROOT, 'tools', 'loader', 'hd_to_mac.py')
TRANSLATE = os.path.join(ROOT, 'tools', 'loader', 'translate.py')


def niveaux(hd):
    return sorted(e for e in os.listdir(hd)
                  if os.path.isdir(os.path.join(hd, e)) and os.path.exists(os.path.join(hd, e, e + '.lvl')))


def _run(cmd, env, log):
    r = subprocess.run(cmd, env=env, capture_output=True, text=True, cwd=ROOT)
    if r.returncode:
        raise RuntimeError(f'{os.path.basename(cmd[1])} {" ".join(cmd[2:])} : {(r.stderr or r.stdout)[-600:]}')
    return r.stdout


def un_niveau(hd, n, sortie, verifier):
    env = dict(os.environ, R3_HD_DATA=hd)
    _run([sys.executable, WALK, f'{n}/{n}', '--hd'], env, None)
    t = os.path.join(hd, n, 'transit.lvl')
    if os.path.exists(t) and os.path.getsize(t) > 4:
        _run([sys.executable, WALK, f'{n}/transit', '--hd'], env, None)
    tmp = os.path.join(sortie, '.hd_' + n)
    if os.path.exists(tmp): shutil.rmtree(tmp)
    _run([sys.executable, H2M, n, tmp], env, None)
    # niveau et transition à leur place ; le fixe (identique d'un niveau à l'autre) écrit une fois
    # EN: level and transition in their place; the fix (identical from one level to another) written once
    os.makedirs(os.path.join(sortie, n), exist_ok=True)
    for f in os.listdir(os.path.join(tmp, n)):
        shutil.move(os.path.join(tmp, n, f), os.path.join(sortie, n, f))
    if not os.path.exists(os.path.join(sortie, 'fix.lvl')):
        for f in ('fix.lvl', 'fix.ptr'):
            if os.path.exists(os.path.join(tmp, f)): shutil.move(os.path.join(tmp, f), os.path.join(sortie, f))
    shutil.rmtree(tmp)
    if verifier:
        out = _run([sys.executable, TRANSLATE, f'--data={sortie}', f'{n}/{n}'], dict(os.environ), None)
        v = [l.strip() for l in out.splitlines() if 'VÉRIFICATION' in l]
        return v[0] if v else '?'
    return 'converti'


def convertir(hd, sortie, liste=None, jobs=4, verifier=False, rapport=print):
    """Convertit le jeu de niveaux HD (fixe + liste) dans sortie (GAMEDATABIN de disposition Mac). Rend {niveau: état}.
    EN: Converts the HD level set (fix + list) into sortie (GAMEDATABIN with Mac layout). Returns {level: status}."""
    os.makedirs(sortie, exist_ok=True)
    env = dict(os.environ, R3_HD_DATA=hd)
    _run([sys.executable, WALK, 'fix', '--hd'], env, None)        # parcours du fixe d'abord (cache partagé) | EN: traversal of the fix first (shared cache)
    liste = liste or niveaux(hd)
    res = {}
    # le premier niveau seul (il écrit le fixe), les autres en parallèle
    # EN: the first level alone (it writes the fix), the others in parallel
    res[liste[0]] = un_niveau(hd, liste[0], sortie, verifier); rapport(f'  HD {liste[0]} : {res[liste[0]]}')
    with cf.ProcessPoolExecutor(max_workers=jobs) as ex:
        fut = {ex.submit(un_niveau, hd, n, sortie, verifier): n for n in liste[1:]}
        for f in cf.as_completed(fut):
            n = fut[f]
            try: res[n] = f.result()
            except Exception as x: res[n] = f'ÉCHEC : {x}'
            rapport(f'  HD {n} : {res[n]} ({len(res)}/{len(liste)})')
    return res


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    opt = dict(a[2:].split('=', 1) if '=' in a else (a[2:], '1') for a in sys.argv[1:] if a.startswith('--'))
    if len(args) != 2: sys.exit(__doc__)
    convertir(args[0], args[1], opt['niveaux'].split(',') if 'niveaux' in opt else None, int(opt.get('jobs', 4)),
              'verifier' in opt)


if __name__ == '__main__':
    main()
