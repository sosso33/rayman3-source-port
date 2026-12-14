#!/usr/bin/env python3
"""r3pack.py : assemble un pack de données de Rayman 3 pour le portage natif, à partir des copies de l'utilisateur.

  r3pack.py --sources=SOURCES.json --profil=fidele|restaure|remaster --sortie=DOSSIER
            [--ordre=gros|petit|source] [--liens] [--ecrans=mac|br3hd] [--niveaux=a,b] [--jobs=N] [--verifier]
            [--sans=niveaux,textures,films,reglages,ecrans]

SOURCES.json (chemins des copies ; seules les entrées utiles au profil sont requises) :
  {"mac": ".../Rayman 3/Data",                  dossier Data du Mac (GAMEDATABIN, drivers, Videos) : base du pack
   "pc": ".../Rayman 3 (PC)",                   installation PC (Gamedatabin, videos)
   "xbox": ".../Hoodlum Havoc (Europe)/extracted",  Xbox 2003 extraite (gamedatabin, videos)
   "hd_textures": ".../USRDIR/Gamedata/World/Graphics/TexturesDDS",   DDS de Rayman 3 HD (PS3)
   "hd_films": ".../RaymanXBLA_Extracted/Videos",   films Bink 1280×720 de Rayman 3 HD (Xbox 360 : fichiers intacts)
   "br3hd": ".../Better Rayman 3 HD/files/added_files"}   pack Better Rayman 3 HD

Sources par élément : docs/plan_ameliorations.md §4.1 (« Pack combiné »).
  | élément            | fidèle         | restauré                        | remaster                                     |
  | niveaux            | Mac            | Mac                             | Mac                                          |
  | réglages .spc      | —              | Xbox 2003                       | Xbox 2003                                    |
  | textures           | Mac            | Mac + Xbox plus grandes (177)   | Better Rayman 3 HD → HD → Xbox → Mac         |
  | écrans (vignettes) | Mac            | Mac                             | Mac (ou Better Rayman 3 HD : --ecrans=br3hd) |
  | films              | PC (.bik)      | Xbox 2003 (.xmv)                | HD (.bik) → Xbox 2003 → PC                   |
  | sons               | Mac            | Mac                             | Mac (sons HD de la PS3 : outil à venir)      |

ORDRE DES OCTETS. Seuls les niveaux (.lvl/.ptr) en dépendent : gros-boutistes sur Mac et HD, petit-boutistes sur PC
et Xbox 2003. --ordre choisit celui du pack (défaut : source, celui du Mac) ; la conversion passe aussi la variante
de disposition (chemin de l'en-tête de niveau : 1024 octets en gros, 260 en petit, règle du portage
R3N_fn_ulLevelPathSize). Détails et contrôles : tools/pack/niveaux.py. Les archives .cnt, les images GF et les
banques de sons sont petit-boutistes sur toutes les plates-formes (le jeu Mac les retourne à la lecture) : rien à
convertir.

Sortie (dossier de données pour R3_DATA_DIR) :
  GAMEDATABIN/            niveaux (ordre choisi), archives de textures et de vignettes, sons (World/Sound), et en
                          restauré/remaster les .spc de la Xbox (<niveau>/<niveau>.spc : XboxDataDir=DOSSIER)
  drivers/, Videos/       copiés du Mac
  films/                  films choisis (lus en premier par le portage : port/video/common/r3_movie.c)
  remplacements/tex32/    textures remplaçantes (GF, mipmaps, zones transparentes remplies) — lues par le crochet de
  remplacements/vignette/ textures du portage (plan §5.3, à écrire) ; sans lui, le jeu garde les archives
  pack.json               provenance de chaque élément, options, avertissements
Données d'Ubisoft et de tiers : le pack va dans un dossier de l'utilisateur, jamais dans le dépôt.
"""
import concurrent.futures as cf, json, os, shutil, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import niveaux as NV  # noqa: E402
import sources as SRC  # noqa: E402
import gfio  # noqa: E402

PROFILS = ('fidele', 'restaure', 'remaster')
# Écart moyen maximal (couleurs prémultipliées, sur 255, à la taille du Mac) pour garder une texture d'une autre
# source : au-delà, c'est un autre dessin (ou une autre disposition), on passe à la source suivante.
SEUIL_ECART = 20
# Textures d'une source à ne jamais prendre : disposition différente de celle du Mac.
EXCLUSIONS = {('hd', 'texts\\typoray3')}   # police de la HD : boutons de manette à la place des symboles du PC


def opts():
    o = {}
    for a in sys.argv[1:]:
        if not a.startswith('--'): sys.exit(f'argument inattendu : {a}\n\n' + __doc__)
        k, _, v = a[2:].partition('=')
        o[k] = v if _ else '1'
    return o


class Pack:
    def __init__(s, sources, profil, sortie, ordre, liens):
        s.S, s.profil, s.out, s.ordre, s.liens = sources, profil, sortie, ordre, liens
        s.rapport = dict(profil=profil, ordre=ordre, sources=sources, elements={}, avertissements=[])

    def avert(s, m):
        s.rapport['avertissements'].append(m); print('  ATTENTION :', m)

    def copier(s, src, dst):
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.lexists(dst): os.remove(dst)
        if s.liens: os.symlink(src, dst)
        else: shutil.copy2(src, dst)

    # -- base : tout le Data du Mac, sauf les niveaux (réécrits) --
    def base(s):
        mac = s.S['mac']; gdb = SRC.trouver(mac, 'GAMEDATABIN')
        lv = set(NV.niveaux(gdb)) if s.ordre != 'source' else set()
        n = 0
        for racine, dirs, fichiers in os.walk(mac):
            rel = os.path.relpath(racine, mac)
            for f in fichiers:
                if f.startswith('._') or f == '.DS_Store': continue
                r = os.path.normpath(os.path.join(rel, f))
                parts = r.split(os.sep)
                if s.ordre != 'source' and parts[0].upper() == 'GAMEDATABIN' and f.lower().endswith(('.lvl', '.ptr')):
                    continue                                   # écrits par niveaux()
                if parts[0] == 'Mac Strings' or parts[0] == 'Icon': continue
                s.copier(os.path.join(racine, f), os.path.join(s.out, r)); n += 1
        s.rapport['elements']['base'] = dict(source='mac', fichiers=n, mode='liens' if s.liens else 'copie')
        print(f'base Mac : {n} fichiers')

    # -- niveaux dans l'ordre choisi --
    def niveaux(s, liste, jobs, verifier):
        if s.ordre == 'source':
            s.rapport['elements']['niveaux'] = dict(source='mac', ordre='gros (inchangé)'); return
        gdb = SRC.trouver(s.S['mac'], 'GAMEDATABIN'); dst = os.path.join(s.out, 'GAMEDATABIN')
        e = '<' if s.ordre == 'petit' else '>'
        liste = liste or NV.niveaux(gdb)
        t0 = time.time(); res = {}
        # le fixe d'abord (premier niveau), puis les autres en parallèle sans le réécrire
        NV.convertir_niveau(gdb, liste[0], dst, e, fix_fait=False); res[liste[0]] = 'écrit'
        with cf.ProcessPoolExecutor(max_workers=jobs) as ex:
            fut = {ex.submit(NV.convertir_niveau, gdb, n, dst, e, True): n for n in liste[1:]}
            for f in cf.as_completed(fut):
                n = fut[f]
                try: f.result(); res[n] = 'écrit'
                except Exception as x: res[n] = f'ÉCHEC : {x}'; s.avert(f'niveau {n} : {x}')
                print(f'  niveau {n} : {res[n]} ({len(res)}/{len(liste)}, {time.time() - t0:.0f} s)')
        ver = {}
        if verifier:
            import tempfile
            for n in (verifier.split(',') if verifier not in ('1', 'tous') else liste):
                os.makedirs(NV.CACHE, exist_ok=True)
                with tempfile.TemporaryDirectory(dir=NV.CACHE) as tmp:
                    ver[n] = NV.verifier(gdb, n, e, tmp); NV.nettoyer_caches(tmp)
                ok = ver[n].get('a_image_native_identique', True) and ver[n]['b_aller_retour_identique'] and 'erreurs 0' in ver[n]['c_verification']
                print(f'  vérification {n} : {"OK" if ok else "ÉCHEC"} {ver[n]}')
                if not ok: s.avert(f'vérification du niveau {n} en échec')
        s.rapport['elements']['niveaux'] = dict(source='mac', ordre=s.ordre, variante='mac (1024)' if e == '>' else 'pc (260)',
                                                 niveaux=res, verification=ver)

    # -- réglages par niveau (.spc de la Xbox) --
    def reglages(s):
        x = s.S.get('xbox')
        if not x: s.avert('pas de source « xbox » : réglages .spc absents'); return
        gx = SRC.trouver(x, 'gamedatabin'); n = 0
        for d in sorted(os.listdir(gx)):
            p = os.path.join(gx, d)
            spc = [f for f in os.listdir(p) if f.lower().endswith('.spc')] if os.path.isdir(p) else []
            for f in spc:
                dd = SRC.trouver(os.path.join(s.out, 'GAMEDATABIN'), d) or os.path.join(s.out, 'GAMEDATABIN', d.lower())
                s.copier(os.path.join(p, f), os.path.join(dd, f.lower())); n += 1
        s.rapport['elements']['reglages'] = dict(source='xbox', fichiers=n, usage='XboxGrading=1, XboxDataDir=<pack>')
        print(f'réglages .spc : {n}')

    # -- textures remplaçantes --
    def textures(s):
        if s.profil == 'fidele': return
        print('inventaire des textures…')
        mac = SRC.mac(s.S['mac'])
        cands = []
        if s.profil == 'remaster':
            if s.S.get('br3hd'): cands.append(SRC.br3hd(s.S['br3hd']))
            else: s.avert('pas de source « br3hd »')
            if s.S.get('hd_textures'): cands.append(SRC.hd(s.S['hd_textures']))
            else: s.avert('pas de source « hd_textures »')
        if s.S.get('xbox'): cands.append(SRC.xbox(s.S['xbox']))
        else: s.avert('pas de source « xbox »')
        dst = os.path.join(s.out, 'remplacements', 'tex32')
        prov = {}; stats = {}; rejets = {}
        for k, m in sorted(mac.items()):
            ref = None; retenu = None
            for c in cands:
                t = c.get(k)
                if t is None or t.w * t.h <= m.w * m.h or (t.source, k) in EXCLUSIONS: continue
                try:
                    ref = ref or m.image()
                    im, flip, ecart = gfio.orienter(t.image(), ref)
                except Exception as x:
                    rejets.setdefault(k, []).append(f'{t.source} : {x}'); continue
                if ecart > SEUIL_ECART:              # autre dessin : source suivante
                    rejets.setdefault(k, []).append(f'{t.source} : écart {ecart:.1f}'); continue
                retenu = (t, im, flip, ecart); break
            if retenu is None: continue
            choix, im, flip, ecart = retenu
            try:
                bpp = 4 if (m.bpp == 4 or gfio.a_alpha(im)) else 3
                if bpp == 4: im = gfio.remplir_transparent(im)
                data = gfio.ecrire(im, bpp)
            except Exception as x:
                s.avert(f'texture {k} ({choix.source}) : {x}'); continue
            p = os.path.join(dst, *k.split('\\')) + '.gf'
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, 'wb').write(data)
            prov[k] = dict(source=choix.source, taille=f'{im.width}x{im.height}', mac=f'{m.w}x{m.h}', retournee=flip,
                           ecart_moyen=round(ecart, 2))
            stats[choix.source] = stats.get(choix.source, 0) + 1
            if len(prov) % 100 == 0: print(f'  {len(prov)} textures…')
        if rejets: print(f'  sources écartées (autre dessin ou erreur) pour {len(rejets)} textures')
        s.rapport['elements']['textures'] = dict(par_source=stats, total=len(prov), detail=prov, rejets=rejets,
                                                  seuil_ecart=SEUIL_ECART, exclusions=sorted(f'{a}:{b}' for a, b in EXCLUSIONS),
                                                  note='lues par le crochet de textures du portage (à écrire, plan §5.3)')
        print(f'textures remplaçantes : {stats}')

    # -- écrans de chargement --
    def ecrans(s, choix):
        if choix != 'br3hd': return
        src = SRC.trouver(s.S.get('br3hd', ''), 'Gamedatabin/vignette.cnt')
        if not src: s.avert('écrans br3hd : vignette.cnt introuvable'); return
        n = 0
        for racine, _, fs in os.walk(src):
            for f in fs:
                if f.lower().endswith('.gf') and not f.startswith('._'):
                    r = os.path.relpath(os.path.join(racine, f), src)
                    s.copier(os.path.join(racine, f), os.path.join(s.out, 'remplacements', 'vignette', r)); n += 1
        s.rapport['elements']['ecrans'] = dict(source='br3hd', fichiers=n, note='images redessinées en 16:9 (pas l\'original agrandi)')
        print(f'écrans de chargement br3hd : {n}')

    # -- films --
    def films(s):
        pc = SRC.films(SRC.trouver(s.S.get('pc', ''), 'videos') if s.S.get('pc') else None, {'.bik'})
        xb = SRC.films(SRC.trouver(s.S.get('xbox', ''), 'videos') if s.S.get('xbox') else None, {'.xmv'})
        hd = SRC.films(s.S.get('hd_films'), {'.bik'})
        hd.pop('logo_esrb', None)
        ordre = {'fidele': [('pc', pc)], 'restaure': [('xbox', xb), ('pc', pc)],
                 'remaster': [('hd', hd), ('xbox', xb), ('pc', pc)]}[s.profil]
        noms = sorted(set(pc) | set(xb) | set(hd))
        prov = {}
        for n in noms:
            for src, d in ordre:
                if n in d:
                    ext = os.path.splitext(d[n])[1].lower()
                    s.copier(d[n], os.path.join(s.out, 'films', n + ext)); prov[n] = src; break
        if not prov: s.avert('aucun film trouvé (sources pc, xbox, hd_films)')
        s.rapport['elements']['films'] = dict(detail=prov, note='un film vient entier d\'une source (montages différents)')
        print(f'films : {len(prov)} ({ {v: list(prov.values()).count(v) for v in set(prov.values())} })')


def main():
    o = opts()
    for k in ('sources', 'profil', 'sortie'):
        if k not in o: sys.exit(__doc__)
    if o['profil'] not in PROFILS: sys.exit(f'profil inconnu : {o["profil"]} ({", ".join(PROFILS)})')
    ordre = o.get('ordre', 'source')
    if ordre not in ('gros', 'petit', 'source'): sys.exit('--ordre=gros|petit|source')
    sources = json.load(open(o['sources']))
    if 'mac' not in sources: sys.exit('la source « mac » (dossier Data du Mac) est la base du pack')
    sortie = os.path.abspath(o['sortie'])
    racine_depot = os.path.dirname(os.path.dirname(HERE))
    if sortie.startswith(racine_depot + os.sep) and not sortie.startswith(os.path.join(racine_depot, 'build') + os.sep):
        sys.exit('la sortie ne doit pas être dans le dépôt (données d\'Ubisoft) ; build/ est toléré')
    sans = set(o.get('sans', '').split(',')) - {''}
    P = Pack(sources, o['profil'], sortie, ordre, 'liens' in o)
    t0 = time.time()
    P.base()
    if 'niveaux' not in sans:
        if 'niveaux' in o and ordre != 'source': P.avert('--niveaux : seuls ces niveaux sont écrits, le pack est incomplet (essai)')
        P.niveaux(o['niveaux'].split(',') if 'niveaux' in o else None, int(o.get('jobs', 4)),
                  o.get('verifier'))
    if o['profil'] != 'fidele' and 'reglages' not in sans: P.reglages()
    if 'textures' not in sans: P.textures()
    if 'ecrans' not in sans: P.ecrans(o.get('ecrans', 'mac'))
    if 'films' not in sans: P.films()
    if o['profil'] == 'remaster': P.avert('sons HD (PS3) pas encore importés : sons du Mac (docs/son_hd.md §6)')
    P.rapport['duree_s'] = round(time.time() - t0)
    json.dump(P.rapport, open(os.path.join(sortie, 'pack.json'), 'w'), indent=1, ensure_ascii=False)
    print(f'pack {o["profil"]} écrit dans {sortie} ({P.rapport["duree_s"]} s) ; rapport : pack.json')


if __name__ == '__main__':
    main()
