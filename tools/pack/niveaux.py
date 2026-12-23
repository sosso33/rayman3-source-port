#!/usr/bin/env python3
"""niveaux.py : niveaux (.lvl/.ptr) dans l'ordre des octets voulu, pour les packs (tools/pack/r3pack.py).

Ce qui dépend de la plate-forme dans un niveau :
  1. l'ORDRE DES OCTETS de chaque champ de plus d'un octet (Mac et HD : gros-boutistes ; PC et Xbox 2003 :
     petit-boutistes). Carte des retournements : tools/pack/carte_ordre.py (types de translate.py) ;
  2. la VARIANTE de disposition : le chemin de l'en-tête de niveau (zone niveau, +0x48) fait 1024 octets sur Mac
     (_MAX_PATH de Macdoze) et 260 sur PC. Le portage déduit la variante de l'ordre (R3N_fn_ulLevelPathSize :
     gros → 1024, petit → 260) : un niveau retourné change donc aussi de variante. Retrait ou ajout de 764 octets
     après les 260 premiers du chemin, avec recalage des mots relogés, des cibles qui visent la zone niveau, des
     pointeurs externes et des décalages bruts d'événements sonores (PLD_tdstLevelMisc.d_ulSoundEventOffsets).
Les fichiers .ptr sont faits de mots de 32 bits : tous retournés ; l'ordre des entrées est gardé.

Vérification (--verifier) :
  a. retournement seul (variante d'origine gardée) relu par translate.py --variante=<origine> : image native
     identique octet pour octet à celle du fichier d'origine (--dump) ;
  b. aller-retour (ordre visé puis ordre d'origine) : fichiers identiques à l'origine ;
  c. translate.py sur le résultat : 0 erreur.

Usage autonome :
  niveaux.py convertir SOURCE SORTIE --ordre=petit|gros [--niveaux=a,b] [--verifier]
SOURCE et SORTIE : dossiers GAMEDATABIN. Données d'Ubisoft : SORTIE est un dossier de l'utilisateur, jamais le dépôt.

EN: niveaux.py: levels (.lvl/.ptr) in the desired byte order, for the packs (tools/pack/r3pack.py).

What depends on the platform in a level:
  1. the BYTE ORDER of each field of more than one byte (Mac and HD: big-endian; PC and Xbox 2003:
     little-endian). Swapping map: tools/pack/carte_ordre.py (types from translate.py);
  2. the layout VARIANT: the path in the level header (level area, +0x48) is 1024 bytes on Mac (_MAX_PATH of
     Macdoze) and 260 on PC. The port deduces the variant from the order (R3N_fn_ulLevelPathSize: big → 1024,
     little → 260): a swapped level therefore also changes variant. Removal or addition of 764 bytes after the
     first 260 of the path, with adjustment of the relocated words, of the targets pointing into the level
     area, of the external pointers and of the raw sound event offsets
     (PLD_tdstLevelMisc.d_ulSoundEventOffsets).
The .ptr files are made of 32-bit words: all swapped; the order of the entries is kept.

Verification (--verifier):
  a. swapping alone (original variant kept) reread by translate.py --variante=<origine>: native image
     identical byte for byte to that of the original file (--dump);
  b. round trip (target order then original order): files identical to the original;
  c. translate.py on the result: 0 errors.

Standalone usage:
  niveaux.py convertir SOURCE OUTPUT --ordre=petit|gros [--niveaux=a,b] [--verifier]
SOURCE and OUTPUT: GAMEDATABIN folders. Ubisoft data: OUTPUT is a folder of the user, never the repo.
"""
import json, os, struct, subprocess, sys, tempfile, hashlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from langue import tr  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
CARTE = os.path.join(HERE, 'carte_ordre.py')
TRANSLATE = os.path.join(ROOT, 'tools', 'loader', 'translate.py')
CACHE = os.path.join(ROOT, 'build', 'pack')
PATH0, PATH_MAC, PATH_PC = 0x48, 1024, 260
DELTA = PATH_MAC - PATH_PC


def trouver(base, rel):
    """Chemin réel de base/rel sans tenir compte de la casse (None s'il manque).
    EN: Actual path of base/rel ignoring case (None if missing)."""
    cur = base
    for part in rel.replace('\\', '/').split('/'):
        if not os.path.isdir(cur): return None
        m = [e for e in os.listdir(cur) if e.lower() == part.lower()]
        if not m: return None
        cur = os.path.join(cur, m[0])
    return cur


def niveaux(source):
    """Noms des niveaux d'un dossier GAMEDATABIN : dossiers <n>/<n>.lvl.
    EN: Level names of a GAMEDATABIN folder: <n>/<n>.lvl folders."""
    out = []
    for e in sorted(os.listdir(source)):
        if os.path.isdir(os.path.join(source, e)) and trouver(source, f'{e}/{e}.lvl'): out.append(e)
    return out


def ordre_fichier(lvl, ptr=None):
    """'>' ou '<'. Avec le .ptr : l'ordre pour lequel taille = 4 + 8 N + 16 × externes (le premier mot du .lvl peut
    être nul, comme dans le fixe). Sans .ptr (transition vide de 4 octets) : le plus petit des deux nombres.

    EN: '>' or '<'. With the .ptr: the order for which size = 4 + 8 N + 16 × externals (the first word of the .lvl may
    be null, as in the fix). Without .ptr (empty 4-byte transition): the smaller of the two numbers."""
    if ptr is not None and len(ptr) >= 4:
        ok = [e for e in '><' if len(ptr) == 4 + 8 * struct.unpack(e + 'I', ptr[:4])[0] + 16 * struct.unpack(e + 'I', lvl[:4])[0]]
        if len(ok) == 1: return ok[0]
        if not ok: raise ValueError(tr('.lvl et .ptr incohérents dans les deux ordres', '.lvl and .ptr inconsistent in both byte orders'))
    a, = struct.unpack('>I', lvl[:4]); b, = struct.unpack('<I', lvl[:4])
    return '>' if a <= b else '<'


def zones_du_niveau(source, n):
    rels = ['fix']
    t = trouver(source, f'{n}/transit.lvl')
    if t and os.path.getsize(t) > 4: rels.append(f'{n}/transit')
    rels.append(f'{n}/{n}')
    return rels


def carte(source, rels, variante=None):
    """Carte de retournement (carte_ordre.py), mise en cache dans build/pack selon les fichiers sources.
    EN: Swapping map (carte_ordre.py), cached in build/pack according to the source files."""
    os.makedirs(CACHE, exist_ok=True)
    h = hashlib.sha1()
    for r in rels:
        for ext in ('.lvl', '.ptr'):
            p = trouver(source, r + ext)
            if p: st = os.stat(p); h.update(f'{p}|{st.st_size}|{st.st_mtime_ns}'.encode())
    h.update(f'{variante}|{os.path.getmtime(CARTE)}'.encode())
    js = os.path.join(CACHE, f'carte_{h.hexdigest()[:16]}.json')
    if not os.path.exists(js):
        cmd = [sys.executable, CARTE, f'--data={source}'] + ([f'--variante={variante}'] if variante else []) + rels + [js]
        subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    return json.load(open(js))


class Fichier:
    """Une zone : en-tête (nombre d'externes), tampon, .ptr (internes, externes) ; valeurs dans l'ordre `e`.
    EN: One area: header (number of externals), buffer, .ptr (internals, externals); values in order `e`."""
    def __init__(s, source, rel):
        s.rel = rel
        lv = open(trouver(source, rel + '.lvl'), 'rb').read()
        p = trouver(source, rel + '.ptr')
        pt = open(p, 'rb').read() if p else None
        s.e = ordre_fichier(lv, pt); e = s.e
        s.next = struct.unpack(e + 'I', lv[:4])[0]; s.area = bytearray(lv[4:])
        s.ints, s.exts = [], []
        if p:
            n = struct.unpack(e + 'I', pt[:4])[0]
            assert len(pt) == 4 + 8 * n + 16 * s.next, (rel, 'taille du .ptr')
            s.ints = [list(x) for x in struct.iter_unpack(e + 'II', pt[4:4 + 8 * n])]
            s.exts = [list(struct.unpack_from(e + 'IIII', pt, 4 + 8 * n + 16 * i)) for i in range(s.next)]
        s.has_ptr = p is not None

    def retourner(s, carte_zone, octree=True):
        """Applique la carte de la zone ; octree=False : sans les nombres des listes de faces (contrôle a :
        le chargeur garde ces octets dans l'ordre du fichier).

        EN: Applies the area's map; octree=False: without the counts of the face lists (check a: the loader keeps these
        bytes in file order)."""
        a = s.area
        for off, size in carte_zone['retournements']: a[off:off + size] = a[off:off + size][::-1]
        if octree:
            for off in carte_zone['nombres_octree']: a[off:off + 2] = a[off:off + 2][::-1]
        s.e = '<' if s.e == '>' else '>'

    def w(s, o): return struct.unpack_from(s.e + 'I', s.area, o)[0]
    def setw(s, o, v): struct.pack_into(s.e + 'I', s.area, o, v)

    def ecrire(s, dest, rel=None):
        rel = rel or s.rel; e = s.e
        os.makedirs(os.path.dirname(os.path.join(dest, rel + '.lvl')) or dest, exist_ok=True)
        with open(os.path.join(dest, rel + '.lvl'), 'wb') as f:
            f.write(struct.pack(e + 'I', len(s.exts))); f.write(s.area)
        if s.has_ptr:
            with open(os.path.join(dest, rel + '.ptr'), 'wb') as f:
                f.write(struct.pack(e + 'I', len(s.ints)))
                for t, o in s.ints: f.write(struct.pack(e + 'II', t, o))
                for x in s.exts: f.write(struct.pack(e + 'IIII', *x))


def changer_chemin(Z, ids, snd, vers):
    """Variante : chemin de l'en-tête de la zone niveau (id 1) de 1024 → 260 (vers='pc') ou 260 → 1024 (vers='mac').
    Z : {id: Fichier} du niveau (fix 0, niveau 1, transition 2), déjà dans l'ordre visé. snd : décalages (dans la
    zone niveau, ordre d'origine) des décalages bruts d'événements sonores visant la zone niveau.

    EN: Variant: path of the level area header (id 1) from 1024 → 260 (vers='pc') or 260 → 1024 (vers='mac').
    Z: {id: Fichier} of the level (fix 0, level 1, transition 2), already in the target order. snd: offsets (in
    the level area, original order) of the raw sound event offsets pointing into the level area."""
    L = Z.get(1)
    if L is None: return
    cut = PATH0 + PATH_PC
    if vers == 'pc':
        reste = L.area[cut:PATH0 + PATH_MAC]
        if any(reste): raise ValueError(tr(f'{L.rel} : chemin de plus de 259 caractères, impossible en variante PC',
                                      f'{L.rel}: path longer than 259 characters, impossible in the PC variant'))
        remap = lambda o: o if o < cut else (o - DELTA if o >= cut + DELTA else None)
    else:
        remap = lambda o: o if o < cut else o + DELTA

    def rm(o):
        r = remap(o)
        if r is None: raise ValueError(tr(f'{L.rel} : mot dans le chemin retiré ({o:#x})', f'{L.rel}: word in the removed path ({o:#x})'))
        return r
    # valeurs : mots relogés qui visent la zone niveau (dans toutes les zones), décalages bruts des sons
    # EN: values: relocated words pointing into the level area (in all areas), raw sound offsets
    for z in Z.values():
        for t, o in z.ints:
            if t == 1: z.setw(o, rm(z.w(o)))
    for o in snd: L.setw(o, rm(L.w(o)))
    # positions : mots relogés situés dans la zone niveau ; pointeurs externes (mot dans oz, cible dans tz)
    # EN: positions: relocated words located in the level area; external pointers (word in oz, target in tz)
    for x in L.ints: x[1] = rm(x[1])
    for z in Z.values():
        for x in z.exts:
            if x[1] == 1: x[0] = rm(x[0])
            if x[3] == 1: x[2] = rm(x[2])
    if vers == 'pc': del L.area[cut:cut + DELTA]
    else: L.area[cut:cut] = bytes(DELTA)


def convertir_niveau(source, n, dest, ordre, fix_fait=None, variante_src=None):
    """Convertit fix (si fix_fait est faux), transit et niveau n de source vers dest dans l'ordre '>' ou '<'.
    Rend le Fichier du fixe écrit (pour ne pas le refaire).

    EN: Converts fix (if fix_fait is false), transit and level n from source to dest in order '>' or '<'.
    Returns the Fichier of the written fix (so as not to redo it)."""
    rels = zones_du_niveau(source, n)
    t = trouver(source, f'{n}/transit.lvl')
    if t and os.path.getsize(t) <= 4:                   # transition vide (un mot nul, sans .ptr) : recopiée | EN: empty transition (a null word, without .ptr): copied
        os.makedirs(os.path.join(dest, n), exist_ok=True)
        open(os.path.join(dest, n, 'transit.lvl'), 'wb').write(open(t, 'rb').read())
    F = {r: Fichier(source, r) for r in rels}
    src = F[rels[-1]].e
    vsrc = variante_src or ('mac' if src == '>' else 'pc')
    vdst = 'mac' if ordre == '>' else 'pc'
    if src == ordre and vsrc == vdst:
        for r, f in F.items():
            if r != 'fix' or not fix_fait: f.ecrire(dest)
        return
    C = carte(source, rels, variante_src)
    ids = {r: C[r]['id'] for r in rels}
    Z = {ids[r]: F[r] for r in rels}
    if src != ordre:
        for r in rels:
            F[r].retourner(C[r])
            F[r].ints = [list(x) for x in F[r].ints]
    if vsrc != vdst:
        changer_chemin(Z, ids, C[rels[-1]]['decalages_sons'], vdst)
    for r in rels:
        if r == 'fix' and fix_fait: continue
        F[r].ecrire(dest)


def dump(data, rel, out, variante=None):
    cmd = [sys.executable, TRANSLATE, f'--data={data}'] + ([f'--variante={variante}'] if variante else []) + [rel, '--dump', out]
    r = subprocess.run(cmd, capture_output=True, text=True)
    err = [l for l in r.stdout.splitlines() if 'VÉRIFICATION' in l]
    if r.returncode: raise RuntimeError(f'translate.py {rel} : {r.stderr[-800:]}')
    return err[0].strip() if err else '?'


def _positions_tampons(img):
    """Image native de translate.py --dump (format de tools/loader/ldrtest.c) → [(id de zone, position du tampon)].
    EN: Native image of translate.py --dump (format of tools/loader/ldrtest.c) → [(area id, buffer position)]."""
    out = []; p = 8; nz = struct.unpack_from('<I', img, 4)[0]
    for _ in range(nz):
        zid, n, asz = struct.unpack_from('<III', img, p); p += 12
        out.append((zid, p)); p += n + asz
        nu = struct.unpack_from('<I', img, p)[0]; p += 4
        for _ in range(nu):
            ln = struct.unpack_from('<IIIH', img, p)[3]; p += 14 + ln
        nd = struct.unpack_from('<I', img, p)[0]; p += 4 + 12 * nd
        ns = struct.unpack_from('<I', img, p)[0]; p += 4 + 24 * ns
    return out


def verifier(source, n, ordre, tmp):
    """Contrôles a, b, c (voir l'en-tête). Rend un dict de résultats.
    EN: Checks a, b, c (see the header). Returns a dict of results."""
    rels = zones_du_niveau(source, n)
    res = {}
    src = Fichier(source, rels[-1]).e
    vsrc = 'mac' if src == '>' else 'pc'
    # a. retournement seul (variante d'origine gardée), relu par translate.py --variante=<origine> : image native
    #    identique à celle de l'origine, aux nombres des listes de faces de l'octree près (octets gardés dans l'ordre
    #    du fichier par le chargeur : retournés ici dans l'image d'origine avant la comparaison)
    # EN: a. swapping alone (original variant kept), reread by translate.py --variante=<origine>: native image
    # identical to that of the original, except for the counts of the octree face lists (bytes kept in file order by
    # the loader: swapped here in the original image before the comparison)
    a = os.path.join(tmp, 'a'); os.makedirs(a, exist_ok=True)
    if src != ordre:
        F = {r: Fichier(source, r) for r in rels}; C = carte(source, rels)
        for r in rels: F[r].retourner(C[r]); F[r].ecrire(a)
        d0, d1 = os.path.join(tmp, 'orig.dump'), os.path.join(tmp, 'a.dump')
        dump(source, rels[-1], d0); res['a_verification'] = dump(a, rels[-1], d1, variante=vsrc)
        octree = {C[r]['id']: C[r]['nombres_octree'] for r in rels}
        img0 = bytearray(open(d0, 'rb').read())
        for zid, pos in _positions_tampons(img0):
            for o in octree.get(zid, []):
                q = pos + o; img0[q:q + 2] = img0[q:q + 2][::-1]
        res['a_image_native_identique'] = bytes(img0) == open(d1, 'rb').read()
    # b. aller-retour
    # EN: b. round trip
    b1, b2 = os.path.join(tmp, 'b1'), os.path.join(tmp, 'b2')
    convertir_niveau(source, n, b1, ordre)
    convertir_niveau(b1, n, b2, src)
    same = True
    for r in rels:
        for ext in ('.lvl', '.ptr'):
            p0 = trouver(source, r + ext)
            if p0 and open(p0, 'rb').read() != open(os.path.join(b2, r + ext), 'rb').read(): same = False
    res['b_aller_retour_identique'] = same
    # c. translate.py sur le résultat (variante naturelle de son ordre)
    # EN: c. translate.py on the result (natural variant of its order)
    res['c_verification'] = dump(b1, rels[-1], os.path.join(tmp, 'c.dump'))
    return res


def nettoyer_caches(tmp):
    """Caches de walk.py (build/loader_claims_data*.json) des dossiers temporaires de la vérification.
    EN: walk.py caches (build/loader_claims_data*.json) of the temporary folders of the verification."""
    import glob
    for f in glob.glob(os.path.join(ROOT, 'build', 'loader_claims_data*.json')):
        try:
            if any(tmp in o for o in json.load(open(f)).get('options', [])): os.remove(f)
        except (OSError, ValueError): pass


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    opt = dict(a[2:].split('=', 1) if '=' in a else (a[2:], '1') for a in sys.argv[1:] if a.startswith('--'))
    if not args or args[0] != 'convertir' or len(args) != 3: sys.exit(__doc__)
    source, dest = args[1], args[2]
    ordre = {'petit': '<', 'gros': '>'}[opt['ordre']]
    liste = opt['niveaux'].split(',') if 'niveaux' in opt else niveaux(source)
    fix_fait = False
    for n in liste:
        convertir_niveau(source, n, dest, ordre, fix_fait=fix_fait); fix_fait = True
        msg = ''
        if 'verifier' in opt:
            os.makedirs(CACHE, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
                msg = json.dumps(verifier(source, n, ordre, tmp), ensure_ascii=False)
                nettoyer_caches(tmp)
        print(f'{n} : écrit {msg}')


if __name__ == '__main__':
    main()
