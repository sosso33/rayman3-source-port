#!/usr/bin/env python3
"""r3pack.py : assemble un pack de données de Rayman 3 pour le portage natif, à partir des copies de l'utilisateur.

  r3pack.py --sources=SOURCES.json --profil=fidele|restaure|remaster|vita --sortie=DOSSIER
            [--ordre=gros|petit|source] [--jeu=mac|hd] [--liens] [--ecrans=mac|br3hd] [--niveaux=a,b] [--jobs=N]
            [--verifier]
            [--sans=base,niveaux,textures,films,reglages,ecrans]
  --sans=base complète un pack existant (pas de recopie du Mac) ; son pack.json est fusionné.
  R3_LANG=fr|en : langue de cette aide et des messages (défaut : celle du système).

SOURCES.json (chemins des copies ; seules les entrées utiles au profil sont requises) :
  {"mac": ".../Rayman 3/Data",                  dossier Data du Mac (GAMEDATABIN, drivers, Videos) : base du pack
   "pc": ".../Rayman 3 (PC)",                   installation PC (Gamedatabin, videos)
   "xbox": ".../Hoodlum Havoc (Europe)/extracted",  Xbox 2003 extraite (gamedatabin, videos)
   "hd_textures": ".../USRDIR/Gamedata/World/Graphics/TexturesDDS",   DDS de Rayman 3 HD (PS3)
   "hd_films": ".../RaymanXBLA_Extracted/Videos",   films Bink 1280×720 de Rayman 3 HD (Xbox 360 : fichiers intacts)
   "br3hd": ".../Better Rayman 3 HD/files/added_files",   pack Better Rayman 3 HD
   "hd_niveaux": ".../RaymanXBLA_Extracted/GAMEDATABIN"}   niveaux de Rayman 3 HD (Xbox 360), pour --jeu=hd

JEU DE NIVEAUX (--jeu) : mac (défaut) ou hd. Avec hd, tout le jeu de niveaux de la HD (fixe compris) remplace celui
du Mac, converti en disposition Mac par tools/pack/niveaux_hd.py (puis dans l'ordre choisi) ; les 64 textures propres
à la HD sont ajoutées aux remplacements. Expérimental : textes illisibles, pas d'ombre des personnages (voir
docs/packs.md).

Sources par élément : docs/plan_ameliorations.md §4.1 (« Pack combiné »).
  | élément            | fidèle         | restauré                        | remaster                                     |
  | niveaux            | Mac            | Mac                             | Mac                                          |
  | réglages .spc      | —              | Xbox 2003                       | Xbox 2003                                    |
  | textures           | Mac            | Mac + Xbox plus grandes (177)   | Better Rayman 3 HD → HD → Xbox → Mac         |
  | écrans (vignettes) | Mac            | Mac                             | Mac (ou Better Rayman 3 HD : --ecrans=br3hd) |
  | films              | PC (.bik)      | Xbox 2003 (.xmv)                | HD (.bik) → Xbox 2003 → PC                   |
  | sons               | Mac            | Mac                             | Mac (sons HD de la PS3 : outil à venir)      |

PROFIL VITA (docs/pack_vita.md) : niveaux du Mac en petit-boutiste (ordre de la console, sauf --ordre), réglages .spc
de la Xbox, textures du Mac (en 16 bits, la console lit les textures à dégradé de transparence dans tex32.cnt :
TexturesAlpha32), films convertis pour SceAvPlayer par tools/video/convert_films.sh (H.264 Baseline et son Ogg :
HD → Xbox 2003 → PC, feral et zonic du Mac). Sans --liens : le dossier se copie tel quel sur la carte mémoire
(ux0:data/rayman3).

ORDRE DES OCTETS. Seuls les niveaux (.lvl/.ptr) en dépendent : gros-boutistes sur Mac et HD, petit-boutistes sur PC
et Xbox 2003. --ordre choisit celui du pack (défaut : source, celui du Mac) ; la conversion passe aussi la variante
de disposition (chemin de l'en-tête de niveau : 1024 octets en gros, 260 en petit, règle du portage
R3N_fn_ulLevelPathSize). Détails et contrôles : tools/pack/niveaux.py. Les archives .cnt, les images GF et les
banques de sons sont petit-boutistes sur toutes les plates-formes (le jeu Mac les retourne à la lecture) : rien à
convertir.

Sortie (dossier de données pour R3_DATA_DIR) :
  GAMEDATABIN/            niveaux (ordre choisi), archives de textures et de vignettes, sons (World/Sound), et en
                          restauré/remaster/vita les .spc de la Xbox (<niveau>/<niveau>.spc, lus quand XboxDataDir est vide)
  drivers/, Videos/       copiés du Mac
  films/                  films choisis (lus en premier par le portage : port/video/common/r3_movie.c)
  remplacements/tex32/    textures remplaçantes (GF, mipmaps, zones transparentes remplies) — lues par le portage
                          (TexturePack, port/glue/r3_texpack.c)
  remplacements/vignette/ écrans de chargement (--ecrans=br3hd) ; pas encore lus : le jeu garde ceux du Mac
  reglages_pack.ini       sauf en fidèle : effets Xbox (et TexturesAlpha32 en vita) activés, sans écraser les choix
                          de l'utilisateur (lu quand son Rayman3Port.ini ne donne pas la clé ; port/win32_config.c)
  pack.json               provenance de chaque élément, options, avertissements
Données d'Ubisoft et de tiers : le pack va dans un dossier de l'utilisateur, jamais dans le dépôt.

EN: r3pack.py: assembles a Rayman 3 data pack for the native port, from the user's copies.

  r3pack.py --sources=SOURCES.json --profil=fidele|restaure|remaster|vita --sortie=DIR
            [--ordre=gros|petit|source] [--jeu=mac|hd] [--liens] [--ecrans=mac|br3hd] [--niveaux=a,b] [--jobs=N]
            [--verifier]
            [--sans=base,niveaux,textures,films,reglages,ecrans]
  --sans=base completes an existing pack (no recopy of the Mac); its pack.json is merged.
  R3_LANG=fr|en: language of this help and of the messages (default: the system's).
  Option names are in French: sortie = output folder, ordre = byte order (gros = big-endian, petit = little-endian),
  jeu = level set, liens = links instead of copies, ecrans = loading screens, niveaux = levels, verifier = check,
  sans = without; profiles: fidele = faithful, restaure = restored.

SOURCES.json (paths of the copies; only the entries useful to the profile are required):
  {"mac": ".../Rayman 3/Data",                  Data folder of the Mac (GAMEDATABIN, drivers, Videos): base
   "pc": ".../Rayman 3 (PC)",                   PC installation (Gamedatabin, videos)
   "xbox": ".../Hoodlum Havoc (Europe)/extracted",  extracted Xbox 2003 (gamedatabin, videos)
   "hd_textures": ".../USRDIR/Gamedata/World/Graphics/TexturesDDS",   DDS of Rayman 3 HD (PS3)
   "hd_films": ".../RaymanXBLA_Extracted/Videos",   1280×720 Bink movies of Rayman 3 HD (Xbox 360: intact)
   "br3hd": ".../Better Rayman 3 HD/files/added_files",   Better Rayman 3 HD pack
   "hd_niveaux": ".../RaymanXBLA_Extracted/GAMEDATABIN"}   levels of Rayman 3 HD (Xbox 360), for --jeu=hd

LEVEL SET (--jeu): mac (default) or hd. With hd, the whole HD level set (fix included) replaces the Mac one,
converted to Mac layout by tools/pack/niveaux_hd.py (then to the chosen order); the 64 HD-specific textures
are added to the replacements. Experimental: unreadable texts, no perso shadows (see docs/packs.md).

Sources per element: docs/plan_ameliorations.md §4.1 (« Pack combiné »).
  | element            | fidele         | restaure                        | remaster                                  |
  | levels             | Mac            | Mac                             | Mac                                       |
  | .spc settings      | —              | Xbox 2003                       | Xbox 2003                                 |
  | textures           | Mac            | Mac + larger Xbox ones (177)    | Better Rayman 3 HD → HD → Xbox → Mac      |
  | screens (vignettes)| Mac            | Mac                             | Mac (or Better Rayman 3 HD: --ecrans=br3hd)|
  | movies             | PC (.bik)      | Xbox 2003 (.xmv)                | HD (.bik) → Xbox 2003 → PC                |
  | sounds             | Mac            | Mac                             | Mac (PS3 HD sounds: tool to come)         |
VITA PROFILE (docs/pack_vita.md): Mac levels in little-endian (console order, unless --ordre), Xbox .spc
settings, Mac textures (in 16 bits, the console reads the textures with a transparency gradient from
tex32.cnt: TexturesAlpha32), movies converted for SceAvPlayer by tools/video/convert_films.sh (H.264 Baseline
and Ogg sound: HD → Xbox 2003 → PC, feral and zonic from the Mac). Without --liens: the folder is copied as is
to the memory card (ux0:data/rayman3).

BYTE ORDER. Only the levels (.lvl/.ptr) depend on it: big-endian on Mac and HD, little-endian on PC and Xbox
2003. --ordre chooses that of the pack (default: source, that of the Mac); the conversion also changes the
layout variant (path of the level header: 1024 bytes in big, 260 in little, port rule
R3N_fn_ulLevelPathSize). Details and checks: tools/pack/niveaux.py. The .cnt archives, GF images and sound
banks are little-endian on all platforms (the Mac game swaps them on reading): nothing to convert.

Output (data folder for R3_DATA_DIR):
  GAMEDATABIN/            levels (chosen order), texture and vignette archives, sounds (World/Sound), and in
                          restaure/remaster/vita the Xbox .spc (<niveau>/<niveau>.spc, read when XboxDataDir
                          is empty)
  drivers/, Videos/       copied from the Mac
  films/                  chosen movies (read first by the port: port/video/common/r3_movie.c)
  remplacements/tex32/    replacement textures (GF, mipmaps, transparent areas filled) — read by the port
                          (TexturePack, port/glue/r3_texpack.c)
  remplacements/vignette/ loading screens (--ecrans=br3hd); not read yet: the game keeps those of the Mac
  reglages_pack.ini       except in fidele: Xbox effects (and TexturesAlpha32 in vita) enabled, without
                          overriding the user's choices (read when their Rayman3Port.ini does not give the
                          key; port/win32_config.c)
  pack.json               origin of each element, options, warnings
Ubisoft and third-party data: the pack goes into a folder of the user, never into the repo.
"""
import concurrent.futures as cf, json, os, shutil, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import niveaux as NV  # noqa: E402
import niveaux_hd as NHD  # noqa: E402
import sources as SRC  # noqa: E402
import gfio  # noqa: E402
from langue import aide, tr  # noqa: E402
from PIL import Image  # noqa: E402

PROFILS = ('fidele', 'restaure', 'remaster', 'vita')
# Écart moyen maximal (couleurs prémultipliées, sur 255, à la taille du Mac) pour garder une texture d'une autre
# source : au-delà, c'est un autre dessin (ou une autre disposition), on passe à la source suivante.
# EN: Maximum mean difference (premultiplied colors, out of 255, at the Mac size) to keep a texture from another
# source: beyond that, it is another drawing (or another layout), and the next source is used.
SEUIL_ECART = 20
# Écart local (gfio.ecart_local, sur 255) au-delà duquel une texture du Mac diffère de celle du PC : Better Rayman 3
# HD, agrandissement des textures du PC, n'est alors pas pris (menupc\\mnu_gen : touches du Mac, flèches et « esc »,
# au lieu de « Ctrl left », « Bksp »… ; seule texture concernée sur 1 399 communes, les autres à 0).
# EN: Local difference (gfio.ecart_local, out of 255) beyond which a Mac texture differs from the PC one: Better
# Rayman 3 HD, an upscale of the PC textures, is then not taken (menupc\\mnu_gen: Mac keys, arrows and "esc",
# instead of "Ctrl left", "Bksp"…; only texture concerned out of 1,399 common ones, the others at 0).
SEUIL_MAC_PC = 10
# Textures d'une source à ne jamais prendre : disposition différente de celle du Mac.
# EN: Textures of a source never to take: layout different from that of the Mac.
EXCLUSIONS = {('hd', 'texts\\typoray3')}   # police de la HD : boutons de manette à la place des symboles du PC | EN: HD font: gamepad buttons in place of the PC symbols


def opts():
    o = {}
    for a in sys.argv[1:]:
        if not a.startswith('--'): sys.exit(tr(f'argument inattendu : {a}', f'unexpected argument: {a}') + '\n\n' + aide(__doc__))
        k, _, v = a[2:].partition('=')
        o[k] = v if _ else '1'
    return o


def ecrire(chemin, texte):
    """Écrit un fichier de la sortie, en retirant d'abord un lien éventuel : jamais à travers lui dans une source.
    EN: Writes a file of the output, first removing any link: never through it into a source."""
    if os.path.islink(chemin): os.remove(chemin)
    with open(chemin, 'w', encoding='utf-8', newline='') as f: f.write(texte)


class Pack:
    def __init__(s, sources, profil, sortie, ordre, liens, jeu='mac'):
        s.S, s.profil, s.out, s.ordre, s.liens, s.jeu = sources, profil, sortie, ordre, liens, jeu
        s.rapport = dict(profil=profil, ordre=ordre, jeu=jeu, sources=sources, elements={}, avertissements=[])

    def avert(s, m):
        s.rapport['avertissements'].append(m); print(tr('  ATTENTION :', '  WARNING:'), m)

    def copier(s, src, dst):
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.lexists(dst): os.remove(dst)
        if s.liens: os.symlink(src, dst)
        else: shutil.copy2(src, dst)

    # -- base : tout le Data du Mac, sauf les niveaux (réécrits) --
    # EN: -- base: the whole Mac Data, except the levels (rewritten) --
    def base(s):
        mac = s.S['mac']; gdb = SRC.trouver(mac, 'GAMEDATABIN')
        niv_ecrits = s.ordre != 'source' or s.jeu == 'hd'
        n = 0
        for racine, dirs, fichiers in os.walk(mac):
            rel = os.path.relpath(racine, mac)
            for f in fichiers:
                if f.startswith('._') or f == '.DS_Store': continue
                r = os.path.normpath(os.path.join(rel, f))
                parts = r.split(os.sep)
                if niv_ecrits and parts[0].upper() == 'GAMEDATABIN' and f.lower().endswith(('.lvl', '.ptr')):
                    continue                                   # écrits par niveaux() | EN: written by niveaux()
                if r in ('pack.json', 'reglages_pack.ini'): continue   # rapport et réglages d'un pack pris comme base : refaits ici | EN: report and settings of a pack used as base: made again here
                if parts[0] == 'Mac Strings' or parts[0].startswith('Icon'): continue   # « Icon\r » : icône Mac | EN: "Icon\r": Mac icon
                s.copier(os.path.join(racine, f), os.path.join(s.out, r)); n += 1
        s.rapport['elements']['base'] = dict(source='mac', fichiers=n, mode='liens' if s.liens else 'copie')
        print(tr(f'base Mac : {n} fichiers',
                 f'Mac base: {n} files'))

    # -- niveaux dans l'ordre choisi --
    # EN: -- levels in the chosen order --
    def niveaux(s, liste, jobs, verifier):
        gdb = SRC.trouver(s.S['mac'], 'GAMEDATABIN'); dst = os.path.join(s.out, 'GAMEDATABIN')
        source = 'mac'
        if s.jeu == 'hd':
            hd = s.S.get('hd_niveaux')
            if not hd: sys.exit(tr('--jeu=hd : source « hd_niveaux » (dossier GAMEDATABIN de Rayman 3 HD) manquante',
                                   '--jeu=hd: "hd_niveaux" source (GAMEDATABIN folder of Rayman 3 HD) missing'))
            etape = os.path.join(s.out, '.niveaux_hd_mac')       # disposition Mac gros-boutiste, retirée à la fin | EN: big-endian Mac layout, removed at the end
            print(tr('jeu de niveaux HD : conversion en disposition Mac…',
                     'HD level set: converting to the Mac layout...'))
            res_hd = NHD.convertir(hd, etape, liste, jobs, bool(verifier))
            echecs = [n for n, v in res_hd.items() if v.startswith('ÉCHEC') or (verifier and 'erreurs 0' not in v)]
            for n in echecs: s.avert(tr(f'niveau HD {n} : {res_hd[n]}',
                                        f'HD level {n}: {res_hd[n]}'))
            s.rapport['elements']['niveaux_hd'] = res_hd
            gdb = etape; source = 'hd'
            if s.ordre in ('source', 'gros'):                       # déjà gros-boutiste, disposition Mac | EN: already big-endian, Mac layout
                for racine, _, fs in os.walk(etape):
                    for f in fs:
                        r = os.path.relpath(os.path.join(racine, f), etape)
                        os.makedirs(os.path.dirname(os.path.join(dst, r)), exist_ok=True)
                        shutil.move(os.path.join(racine, f), os.path.join(dst, r))
                shutil.rmtree(etape)
                s.rapport['elements']['niveaux'] = dict(source='hd', ordre='gros', variante='mac (1024)'); return
        if s.ordre == 'source':
            s.rapport['elements']['niveaux'] = dict(source='mac', ordre='gros (inchangé)'); return
        e = '<' if s.ordre == 'petit' else '>'
        liste = liste or NV.niveaux(gdb)
        t0 = time.time(); res = {}
        # le fixe d'abord (premier niveau), puis les autres en parallèle sans le réécrire
        # EN: the fix first (first level), then the others in parallel without rewriting it
        NV.convertir_niveau(gdb, liste[0], dst, e, fix_fait=False); res[liste[0]] = 'écrit'
        with cf.ProcessPoolExecutor(max_workers=jobs) as ex:
            fut = {ex.submit(NV.convertir_niveau, gdb, n, dst, e, True): n for n in liste[1:]}
            for f in cf.as_completed(fut):
                n = fut[f]
                try: f.result(); res[n] = 'écrit'
                except Exception as x: res[n] = f'ÉCHEC : {x}'; s.avert(tr(f'niveau {n} : {x}',
                                                                           f'level {n}: {x}'))
                print(tr(f'  niveau {n} : {res[n]} ({len(res)}/{len(liste)}, {time.time() - t0:.0f} s)',
                         f'  level {n}: {res[n].replace("écrit", "written").replace("ÉCHEC :", "FAILED:")} ({len(res)}/{len(liste)}, {time.time() - t0:.0f} s)'))
        ver = {}
        if verifier:
            import tempfile
            for n in (verifier.split(',') if verifier not in ('1', 'tous') else liste):
                os.makedirs(NV.CACHE, exist_ok=True)
                with tempfile.TemporaryDirectory(dir=NV.CACHE) as tmp:
                    ver[n] = NV.verifier(gdb, n, e, tmp); NV.nettoyer_caches(tmp)
                ok = ver[n].get('a_image_native_identique', True) and ver[n]['b_aller_retour_identique'] and 'erreurs 0' in ver[n]['c_verification']
                print(tr(f'  vérification {n} : {"OK" if ok else "ÉCHEC"} {ver[n]}',
                         f'  check {n}: {"OK" if ok else "FAILED"} {ver[n]}'))
                if not ok: s.avert(tr(f'vérification du niveau {n} en échec',
                                      f'check of level {n} failed'))
        s.rapport['elements']['niveaux'] = dict(source=source, ordre=s.ordre, variante='mac (1024)' if e == '>' else 'pc (260)',
                                                 niveaux=res, verification=ver)
        if source == 'hd': shutil.rmtree(gdb, ignore_errors=True)

    # -- réglages par niveau (.spc de la Xbox) --
    # EN: -- per-level settings (Xbox .spc) --
    def reglages(s):
        x = s.S.get('xbox')
        if not x: s.avert(tr('pas de source « xbox » : réglages .spc absents',
                             'no "xbox" source: .spc settings missing')); return
        gx = SRC.trouver(x, 'gamedatabin'); n = 0
        for d in sorted(os.listdir(gx)):
            p = os.path.join(gx, d)
            spc = [f for f in os.listdir(p) if f.lower().endswith('.spc')] if os.path.isdir(p) else []
            for f in spc:
                dd = SRC.trouver(os.path.join(s.out, 'GAMEDATABIN'), d) or os.path.join(s.out, 'GAMEDATABIN', d.lower())
                s.copier(os.path.join(p, f), os.path.join(dd, f.lower())); n += 1
        s.rapport['elements']['reglages'] = dict(source='xbox', fichiers=n, usage='XboxGrading=1, XboxGlow=1 (XboxDataDir vide)')
        print(tr(f'réglages .spc : {n}',
                 f'.spc settings: {n}'))

    # -- réglages du portage activés par le pack (port/win32_config.c : reglages_pack.ini, lu après ceux de l'utilisateur)
    # EN: -- port settings enabled by the pack (port/win32_config.c: reglages_pack.ini, read after the user's)
    def ini(s):
        cles = dict(XboxGrading=1, XboxGlow=1, XboxScreenFx=1, XboxLensDrops=1, XboxMirrorBlur=1)
        if s.profil == 'vita': cles['TexturesAlpha32'] = 1
        if 'reglages' not in s.rapport['elements']:
            # le halo tire du .spc la liste des textures qui brillent ; l'étalonnage garde sa retouche commune
            # EN: the halo takes the list of glowing textures from the .spc; the grading keeps its common adjustment
            cles.pop('XboxGlow')
            s.avert(tr('pas de .spc : XboxGlow non activé (sans effet sans eux), XboxGrading sans la teinte de chaque niveau',
                       'no .spc: XboxGlow not enabled (no effect without them), XboxGrading without the tint of each level'))
        texte = tr('; Réglages activés par le pack (profil %s) : le portage les lit quand le fichier de l\'utilisateur\r\n'
                   '; (Preferences/Rayman3Port.ini) ne donne pas la clé, et les reprend en le créant. XboxDataDir vide :\r\n'
                   '; les .spc du pack (GAMEDATABIN/<niveau>/).\r\n[Rayman3]\r\n',
                   '; Settings enabled by the pack (%s profile): the port reads them when the user\'s file\r\n'
                   '; (Preferences/Rayman3Port.ini) does not give the key, and copies them when creating it. Empty XboxDataDir:\r\n'
                   '; the .spc files of the pack (GAMEDATABIN/<level>/).\r\n[Rayman3]\r\n') % s.profil
        texte += ''.join(f'{k}={v}\r\n' for k, v in cles.items())
        ecrire(os.path.join(s.out, 'reglages_pack.ini'), texte)
        s.rapport['elements']['ini'] = dict(fichier='reglages_pack.ini', cles=cles)
        print(tr('réglages du pack : ',
                 'pack settings: ') + ', '.join(cles))

    # -- textures remplaçantes --
    # EN: -- replacement textures --
    def textures_hd(s):
        """Jeu de niveaux HD : textures que les niveaux HD demandent et que les archives du Mac n'ont pas (menus et
        galerie d'art de la HD, quelques textures de niveaux), prises dans les DDS de la HD.

        EN: HD level set: textures that the HD levels request and the Mac archives do not have (HD menus and art
        gallery,
        a few level textures), taken from the HD DDS."""
        if s.jeu != 'hd': return
        if not s.S.get('hd_textures'): s.avert(tr('--jeu=hd sans « hd_textures » : textures propres à la HD absentes',
                                                  '--jeu=hd without "hd_textures": textures specific to the HD version missing')); return
        import struct as _st
        mac = SRC.mac(s.S['mac']); hd = SRC.hd(s.S['hd_textures'])
        noms = set()
        for racine, _, fs in os.walk(s.S['hd_niveaux']):
            for f in fs:
                if f.lower().endswith('.bhf'):
                    d = open(os.path.join(racine, f), 'rb').read(); n = _st.unpack_from('>I', d, 0)[0]
                    noms |= {SRC.cle(d[4 + 276 * i + 16:4 + 276 * i + 276].split(b'\0')[0].decode('latin1')) for i in range(n)}
        manq = sorted(k for k in noms if k not in mac)
        dst = os.path.join(s.out, 'remplacements', 'tex32'); ok = []
        for k in manq:
            if k not in hd: s.avert(tr(f'texture HD {k} introuvable dans les DDS',
                                       f'HD texture {k} not found in the DDS files')); continue
            im = hd[k].image(); bpp = 4 if gfio.a_alpha(im) else 3
            if bpp == 4: im = gfio.remplir_transparent(im)
            p = os.path.join(dst, *k.split('\\')) + '.gf'; os.makedirs(os.path.dirname(p), exist_ok=True)
            if os.path.islink(p): os.remove(p)
            open(p, 'wb').write(gfio.ecrire(im, bpp)); ok.append(k)
        s.rapport['elements']['textures_hd_propres'] = ok
        print(tr(f'textures propres à la HD : {len(ok)} / {len(manq)}',
                 f'textures specific to the HD version: {len(ok)} / {len(manq)}'))

    def textures(s):
        if s.profil in ('fidele', 'vita'): return
        print(tr('inventaire des textures…',
                 'listing the textures...'))
        mac = SRC.mac(s.S['mac'])
        cands = []
        if s.profil == 'remaster':
            if s.S.get('br3hd'): cands.append(SRC.br3hd(s.S['br3hd']))
            else: s.avert(tr('pas de source « br3hd »',
                             'no "br3hd" source'))
            if s.S.get('hd_textures'): cands.append(SRC.hd(s.S['hd_textures']))
            else: s.avert(tr('pas de source « hd_textures »',
                             'no "hd_textures" source'))
        if s.S.get('xbox'): cands.append(SRC.xbox(s.S['xbox']))
        else: s.avert(tr('pas de source « xbox »',
                         'no "xbox" source'))
        pc = SRC.pc(s.S['pc']) if s.S.get('pc') else {}
        if s.profil == 'remaster' and not pc: s.avert(tr('pas de source « pc » : textures propres au Mac non détectées',
                                                         'no "pc" source: textures specific to the Mac not detected'))
        def propre_au_mac(k, ref):                   # le Mac diffère du PC : Better Rayman 3 HD reprend le PC | EN: the Mac differs from the PC: Better Rayman 3 HD takes up the PC
            p = pc.get(k)
            if p is None: return False
            try:
                b = gfio.premultiplie(p.image().resize(ref.size, Image.BOX))
                return gfio.ecart_local(gfio.premultiplie(ref), b) > SEUIL_MAC_PC
            except Exception:
                return False
        dst = os.path.join(s.out, 'remplacements', 'tex32')
        prov = {}; stats = {}; rejets = {}
        for k, m in sorted(mac.items()):
            ref = None; retenu = None; mac_seul = None
            for c in cands:
                t = c.get(k)
                if t is None or t.w * t.h <= m.w * m.h or (t.source, k) in EXCLUSIONS: continue
                try:
                    ref = ref or m.image()
                    if t.source == 'br3hd':
                        if mac_seul is None: mac_seul = propre_au_mac(k, ref)
                        if mac_seul:
                            rejets.setdefault(k, []).append('br3hd : texture du PC, différente de celle du Mac'); continue
                    im, flip, ecart, _ = gfio.orienter(t.image(), ref)
                except Exception as x:
                    rejets.setdefault(k, []).append(f'{t.source} : {x}'); continue
                if ecart > SEUIL_ECART:              # autre dessin : source suivante | EN: other drawing: next source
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
            if os.path.islink(p): os.remove(p)
            open(p, 'wb').write(data)
            prov[k] = dict(source=choix.source, taille=f'{im.width}x{im.height}', mac=f'{m.w}x{m.h}', retournee=flip,
                           ecart_moyen=round(ecart, 2))
            stats[choix.source] = stats.get(choix.source, 0) + 1
            if len(prov) % 100 == 0: print(f'  {len(prov)} textures...')
        if rejets: print(tr(f'  sources écartées (autre dessin ou erreur) pour {len(rejets)} textures',
                            f'  sources rejected (different drawing or error) for {len(rejets)} textures'))
        s.rapport['elements']['textures'] = dict(par_source=stats, total=len(prov), detail=prov, rejets=rejets,
                                                  seuil_ecart=SEUIL_ECART, seuil_mac_pc=SEUIL_MAC_PC, exclusions=sorted(f'{a}:{b}' for a, b in EXCLUSIONS),
                                                  note='lues par le crochet de textures du portage (à écrire, plan §5.3)')
        print(tr(f'textures remplaçantes : {stats}',
                 f'replacement textures: {stats}'))

    # -- écrans de chargement --
    # EN: -- loading screens --
    def ecrans(s, choix):
        if choix != 'br3hd': return
        src = SRC.trouver(s.S.get('br3hd', ''), 'Gamedatabin/vignette.cnt')
        if not src: s.avert(tr('écrans br3hd : vignette.cnt introuvable',
                               'br3hd screens: vignette.cnt not found')); return
        n = 0
        for racine, _, fs in os.walk(src):
            for f in fs:
                if f.lower().endswith('.gf') and not f.startswith('._'):
                    r = os.path.relpath(os.path.join(racine, f), src)
                    s.copier(os.path.join(racine, f), os.path.join(s.out, 'remplacements', 'vignette', r)); n += 1
        s.rapport['elements']['ecrans'] = dict(source='br3hd', fichiers=n, note='images redessinées en 16:9 (pas l\'original agrandi)')
        print(tr(f'écrans de chargement br3hd : {n}',
                 f'br3hd loading screens: {n}'))

    # -- films --
    # EN: -- movies --
    def films_vita(s):
        """Films pour la Vita : convert_films.sh (H.264 Baseline 3.1, son Ogg par langue) ; même ordre de sources que
        le script (HD → Xbox 2003 → PC ; feral, zonic du Mac).

        EN: Movies for the Vita: convert_films.sh (H.264 Baseline 3.1, Ogg sound per language); same source order as the
        script (HD → Xbox 2003 → PC; feral, zonic from the Mac)."""
        import subprocess
        pc = SRC.trouver(s.S.get('pc', ''), 'videos') if s.S.get('pc') else ''
        xb = SRC.trouver(s.S.get('xbox', ''), 'videos') if s.S.get('xbox') else ''
        mac = SRC.trouver(s.S['mac'], 'Videos') or ''
        hd = s.S.get('hd_films', '')
        dst = os.path.join(s.out, 'films')
        script = os.path.join(os.path.dirname(os.path.dirname(HERE)), 'tools', 'video', 'convert_films.sh')
        r = subprocess.run(['sh', script, dst, hd or '', pc or '', mac, xb or ''], capture_output=True, text=True)
        if r.returncode != 0: s.avert('convert_films.sh : ' + (r.stderr.strip().splitlines() or [tr('échec', 'failed')])[-1])
        srcs = [('hd', SRC.films(hd, {'.bik'})), ('xbox', SRC.films(xb, {'.xmv'})), ('pc', SRC.films(pc, {'.bik'})),
                ('mac', SRC.films(mac, {'.mov'}))]
        prov = {}
        for f in sorted(os.listdir(dst)) if os.path.isdir(dst) else []:
            n, e = os.path.splitext(f)
            if e != '.mp4': continue
            prov[n] = next((nom for nom, d in srcs if n in d), '?')
        return prov

    def films(s):
        if s.profil == 'vita':
            prov = s.films_vita()
            s._retirer_videos(prov)
            s.rapport['elements']['films'] = dict(detail=prov, format='H.264 Baseline 3.1 + Ogg Vorbis (SceAvPlayer)')
            print(tr('films :', 'movies:') + f' {len(prov)} ({ {v: list(prov.values()).count(v) for v in set(prov.values())} })')
            return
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
        if not prov: s.avert(tr('aucun film trouvé (sources pc, xbox, hd_films)',
                                'no movie found (pc, xbox, hd_films sources)'))
        retires = s._retirer_videos(prov)
        s.rapport['elements']['films'] = dict(detail=prov, retires_de_Videos=sorted(retires),
                                              note='un film vient entier d\'une source (montages différents)')
        print(tr('films :', 'movies:') + f' {len(prov)} ({ {v: list(prov.values()).count(v) for v in set(prov.values())} })')

    def _retirer_videos(s, prov):
        # Videos/ (copie du Mac) : les films remplacés sont retirés (image .mov/.mp4 et pistes de son .mp3 de data/) ;
        # les .smil restent (le jeu les ouvre ; le portage joue alors films/) ; feral et zonic (propres au Mac) aussi,
        # sauf en profil vita (convertis dans films/ comme les autres).
        # EN: Videos/ (copy of the Mac one): the replaced movies are removed (.mov/.mp4 picture and .mp3 sound tracks of
        # data/); the .smil stay (the game opens them; the port then plays films/); feral and zonic (Mac-specific) too,
        # except in the vita profile (converted into films/ like the others).
        vid = SRC.trouver(s.out, 'Videos') if os.path.isdir(s.out) else None
        retires = []
        if vid and os.path.isdir(vid):
            for racine, _, fs in os.walk(vid):
                for f in fs:
                    b, e = os.path.splitext(f.lower())
                    if e in ('.mov', '.mp4') and b in prov or e == '.mp3' and b.rsplit('_', 1)[0] in prov:
                        os.remove(os.path.join(racine, f)); retires.append(os.path.relpath(os.path.join(racine, f), vid))
        print(tr(f'Videos/ : {len(retires)} fichiers Mac remplacés retirés',
                 f'Videos/: {len(retires)} replaced Mac files removed'))
        return retires


def main():
    o = opts()
    for k in ('sources', 'profil', 'sortie'):
        if k not in o: sys.exit(aide(__doc__))
    if o['profil'] not in PROFILS: sys.exit(tr(f'profil inconnu : {o["profil"]} ({", ".join(PROFILS)})',
                                               f'unknown profile: {o["profil"]} ({", ".join(PROFILS)})'))
    ordre = o.get('ordre', 'petit' if o['profil'] == 'vita' else 'source')
    if ordre not in ('gros', 'petit', 'source'): sys.exit('--ordre=gros|petit|source')
    sources = json.load(open(o['sources']))
    if 'mac' not in sources: sys.exit(tr('la source « mac » (dossier Data du Mac) est la base du pack',
                                         'the "mac" source (Data folder of the Mac version) is the base of the pack'))
    sortie = os.path.abspath(o['sortie'])
    racine_depot = os.path.dirname(os.path.dirname(HERE))
    if sortie.startswith(racine_depot + os.sep) and not sortie.startswith(os.path.join(racine_depot, 'build') + os.sep):
        sys.exit(tr('la sortie ne doit pas être dans le dépôt (données d\'Ubisoft) ; build/ est toléré',
                    'the output must not be in the repository (Ubisoft data); build/ is allowed'))
    sans = set(o.get('sans', '').split(',')) - {''}
    jeu = o.get('jeu', 'mac')
    if jeu not in ('mac', 'hd'): sys.exit('--jeu=mac|hd')
    P = Pack(sources, o['profil'], sortie, ordre, 'liens' in o, jeu)
    t0 = time.time()
    ancien = os.path.join(sortie, 'pack.json')
    if 'base' in sans:
        if not os.path.exists(ancien): sys.exit(tr('--sans=base : pas de pack.json dans la sortie (pack à compléter)',
                                                   '--sans=base: no pack.json in the output (pack to complete)'))
        a = json.load(open(ancien))
        if a.get('profil') != o['profil']: P.avert(tr(f'pack existant de profil {a.get("profil")}, complété en {o["profil"]}',
                                                      f'existing pack of profile {a.get("profil")}, completed as {o["profil"]}'))
        P.rapport['elements'] = a.get('elements', {}); P.rapport['avertissements'] = a.get('avertissements', [])
    else:
        P.base()
    if 'niveaux' not in sans:
        if 'niveaux' in o and ordre != 'source': P.avert(tr('--niveaux : seuls ces niveaux sont écrits, le pack est incomplet (essai)',
                                                            '--niveaux: only these levels are written, the pack is incomplete (test)'))
        P.niveaux(o['niveaux'].split(',') if 'niveaux' in o else None, int(o.get('jobs', 4)),
                  o.get('verifier'))
    if o['profil'] != 'fidele' and 'reglages' not in sans: P.reglages()
    if 'textures' not in sans: P.textures(); P.textures_hd()
    if 'ecrans' not in sans:
        if o['profil'] == 'vita' and o.get('ecrans', 'mac') != 'mac':
            P.avert(tr('écrans remplaçants : pas encore lus par le jeu (remplacements/vignette), écrans du Mac gardés',
                       'replacement screens: not read by the game yet (remplacements/vignette), Mac screens kept'))
        else: P.ecrans(o.get('ecrans', 'mac'))
    if 'films' not in sans: P.films()
    if o['profil'] != 'fidele' and 'ini' not in sans: P.ini()
    if o['profil'] == 'remaster': P.avert(tr('sons HD (PS3) pas encore importés : sons du Mac (docs/son_hd.md §6)',
                                             'HD sounds (PS3) not imported yet: Mac sounds (docs/son_hd.md §6)'))
    P.rapport['duree_s'] = round(time.time() - t0)
    ecrire(os.path.join(sortie, 'pack.json'), json.dumps(P.rapport, indent=1, ensure_ascii=False))
    print(tr(f'pack {o["profil"]} écrit dans {sortie} ({P.rapport["duree_s"]} s) ; rapport : pack.json',
             f'{o["profil"]} pack written to {sortie} ({P.rapport["duree_s"]} s); report: pack.json'))


if __name__ == '__main__':
    main()
