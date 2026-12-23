"""sources.py : inventaire des textures et des films des copies de l'utilisateur (lecture seule).

Clé d'une texture : « dossier\\nom » en minuscules, sans extension (ex. « mountain\\mo_sapin01 »), comme dans les
archives .cnt du jeu. Chaque source rend {clé: Texture} avec largeur, hauteur et une fonction de lecture (RGBA).

Sources (docs/xbox_2003.md, docs/hd_xbox360.md, docs/plan_ameliorations.md §4.1) :
  - mac / pc   : archives tex32.cnt (Mac) ou tex32_1/_2.cnt (PC), images GF ;
  - xbox       : Xbox 2003, gamedatabin/*/<zone>.bhf/.btf (ressources D3D Xbox, DXT1/5, un niveau) ; noms pris dans
                 la table de pointeurs du .lvl vers les GLI_tdstTexture (alignée sur la fin du .bhf ; contrôle par
                 les dimensions) ;
  - hd         : Rayman 3 HD, DDS de la PS3 (USRDIR/Gamedata/World/Graphics/TexturesDDS ; niveau 0 identique aux
                 .btf de la Xbox 360) ;
  - br3hd      : pack Better Rayman 3 HD (files/added_files/Gamedatabin/tex32_1.cnt/ et tex32_2.cnt/ : dossiers de .gf).

EN: sources.py: inventory of the textures and movies of the user's copies (read-only).

Texture key: "folder\\name" in lowercase, without extension (e.g. "mountain\\mo_sapin01"), as in the game's .cnt
archives. Each source returns {key: Texture} with width, height and a reading function (RGBA).

Sources (docs/xbox_2003.md, docs/hd_xbox360.md, docs/plan_ameliorations.md §4.1):
  - mac / pc   : tex32.cnt archives (Mac) or tex32_1/_2.cnt (PC), GF images;
  - xbox       : Xbox 2003, gamedatabin/*/<zone>.bhf/.btf (Xbox D3D resources, DXT1/5, one level); names taken
                 from the pointer table of the .lvl to the GLI_tdstTexture (aligned on the end of the .bhf;
                 checked by the dimensions);
  - hd         : Rayman 3 HD, PS3 DDS (USRDIR/Gamedata/World/Graphics/TexturesDDS; level 0 identical to the
                 Xbox 360 .btf);
  - br3hd      : Better Rayman 3 HD pack (files/added_files/Gamedatabin/tex32_1.cnt/ and tex32_2.cnt/: folders
                 of .gf).
"""
import glob, io, os, re, struct, sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'donnees'))
import cnt  # noqa: E402
import gfio  # noqa: E402


def cle(chemin):
    return os.path.splitext(chemin.replace('/', '\\').lower())[0].lstrip('\\')


def trouver(base, rel):
    cur = base
    for part in rel.replace('\\', '/').split('/'):
        if not os.path.isdir(cur): return None
        m = [e for e in os.listdir(cur) if e.lower() == part.lower()]
        if not m: return None
        cur = os.path.join(cur, m[0])
    return cur


class Texture:
    def __init__(s, source, w, h, lire, bpp=None, info=''):
        s.source, s.w, s.h, s._lire, s.bpp, s.info = source, w, h, lire, bpp, info
    def image(s): return s._lire()
    def __repr__(s): return f'<{s.source} {s.w}x{s.h} {s.info}>'


# ---- archives .cnt (Mac, PC) ---------------------------------------------------------------------------------------
# EN: ---- .cnt archives (Mac, PC)
# ---------------------------------------------------------------------------------------
def _cnt_entree(path, e):
    f = open(path, 'rb'); f.seek(e['pos']); b = bytearray(f.read(16)); k = bytes.fromhex(e['xor'])
    if k != b'\0\0\0\0':
        for j in range(16): b[j] ^= k[j & 3]
    return struct.unpack_from('<IIIBB', b)


def archives(nom, chemins):
    res = {}
    for p in chemins:
        if not p or not os.path.exists(p): continue
        if os.path.isdir(p):                                   # pack Better Rayman 3 HD : dossier de .gf | EN: Better Rayman 3 HD pack: folder of .gf
            for q in glob.glob(os.path.join(p, '**', '*.gf'), recursive=True):
                if os.path.basename(q).startswith('._'): continue
                b = open(q, 'rb').read(16)
                if len(b) < 15: continue
                fmt, w, h, bpp, lv = struct.unpack_from('<IIIBB', b)
                k = cle(os.path.relpath(q, p))
                res.setdefault(k, Texture(nom, w, h, (lambda q=q: gfio.lire(open(q, 'rb').read())[0]), bpp,
                                          dict(fichier=q, niveaux=lv)))
            continue
        r = cnt.parse(p)
        for e in r['files']:
            fmt, w, h, bpp, lv = _cnt_entree(p, e)
            k = cle((e['dir'] + '\\' if e['dir'] else '') + e['name'])
            res.setdefault(k, Texture(nom, w, h, (lambda p=p, e=e: gfio.lire(cnt.content(p, e))[0]), bpp,
                                      dict(archive=p, niveaux=lv, brut=(lambda p=p, e=e: cnt.content(p, e)))))
    return res


def mac(data_dir):
    return archives('mac', [trouver(data_dir, 'GAMEDATABIN/tex32.cnt')])


def pc(pc_dir):
    return archives('pc', [trouver(pc_dir, 'Gamedatabin/tex32_1.cnt'), trouver(pc_dir, 'Gamedatabin/tex32_2.cnt')])


def br3hd(dossier):
    return archives('br3hd', [trouver(dossier, 'Gamedatabin/tex32_1.cnt'), trouver(dossier, 'Gamedatabin/tex32_2.cnt')])


# ---- DDS (HD) ------------------------------------------------------------------------------------------------------
def hd(textures_dds):
    res = {}
    for p in glob.glob(os.path.join(textures_dds, '**', '*.dds'), recursive=True):
        if os.path.basename(p).startswith('._'): continue
        b = open(p, 'rb').read(128)
        if b[:4] != b'DDS ': continue
        h, w = struct.unpack_from('<II', b, 12)
        res.setdefault(cle(os.path.relpath(p, textures_dds)),
                       Texture('hd', w, h, (lambda p=p: Image.open(p).convert('RGBA')), None, dict(fichier=p)))
    return res


# ---- Xbox 2003 -----------------------------------------------------------------------------------------------------
_NOM = re.compile(rb'[\x20-\x7e]{3,}\.(?:tga|bmp|gf)\x00', re.I)
_FMT = {0x0c: b'DXT1', 0x0e: b'DXT3', 0x0f: b'DXT5'}


def _dds(w, h, four, data):
    hdr = struct.pack('<4sIIIIIII44sII4sIIIII5I', b'DDS ', 124, 0x1007, h, w, len(data), 0, 1, b'\0' * 44, 32, 4,
                      four, 0, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0)
    return Image.open(io.BytesIO(hdr + data)).convert('RGBA')


def _xbox_zone(base):
    """→ [(nom, entrée)] d'une zone Xbox (base sans extension), entrées contrôlées par les dimensions.
    EN: → [(name, entry)] of an Xbox area (base without extension), entries checked by the dimensions."""
    d = open(base + '.bhf', 'rb').read(); n = struct.unpack_from('<I', d, 0)[0]
    E = []
    for i in range(n):
        com, data, lock, fmt, size = struct.unpack_from('<5I', d, 4 + 20 * i)
        E.append(dict(fmt=(fmt >> 8) & 0xff, w=1 << ((fmt >> 20) & 15), h=1 << ((fmt >> 24) & 15), off=data))
    lv = open(base + '.lvl', 'rb').read(); area = lv[4:]
    if not os.path.exists(base + '.ptr'): return []
    pt = open(base + '.ptr', 'rb').read(); m = struct.unpack('<I', pt[:4])[0]
    ints = {o for t, o in struct.iter_unpack('<II', pt[4:4 + 8 * m])}
    starts = {}
    for mm in _NOM.finditer(lv):
        b = mm.start() - 0x4a - 4                                  # GLI_tdstTexture : nom à +0x4a | EN: GLI_tdstTexture: name at +0x4a
        if b >= 0:
            h, w = struct.unpack_from('<HH', area, b + 0x18)
            if 0 < w <= 4096 and 0 < h <= 4096: starts[b] = (mm.group(0)[:-1].decode('latin1'), w, h)
    hits = sorted(o for o in ints if o + 4 <= len(area) and struct.unpack_from('<I', area, o)[0] in starts)
    runs, cur = [], []
    for o in hits:
        if cur and o - cur[-1] == 4: cur.append(o)
        else:
            if cur: runs.append(cur)
            cur = [o]
    if cur: runs.append(cur)
    if not runs: return []
    r = max(runs, key=len); k = n - len(r); out = []
    for i, o in enumerate(r):
        nom, w, h = starts[struct.unpack_from('<I', area, o)[0]]
        e = E[i + k] if 0 <= i + k < n else None
        if e and (e['w'], e['h']) == (w, h) and e['fmt'] in _FMT: out.append((nom, e))
    return out


def xbox(extracted):
    res = {}
    gdb = trouver(extracted, 'gamedatabin')
    if not gdb: return res
    for bhf in sorted(glob.glob(os.path.join(gdb, '**', '*.bhf'), recursive=True)):
        base = bhf[:-4]
        if not os.path.exists(base + '.lvl'): continue
        for nom, e in _xbox_zone(base):
            k = cle(nom)
            if k in res: continue
            bs = 8 if e['fmt'] == 0x0c else 16
            ln = max(1, e['w'] // 4) * max(1, e['h'] // 4) * bs

            def lire(btf=base + '.btf', e=e, ln=ln):
                f = open(btf, 'rb'); f.seek(e['off']); return _dds(e['w'], e['h'], _FMT[e['fmt']], f.read(ln))
            res[k] = Texture('xbox', e['w'], e['h'], lire, None, dict(fichier=base + '.btf'))
    return res


# ---- films ---------------------------------------------------------------------------------------------------------
# EN: ---- movies
# --------------------------------------------------------------------------------------------------------
def films(dossier, extensions):
    """{nom en minuscules: chemin} des films d'un dossier (extensions données, casse ignorée).
    EN: {lowercase name: path} of the movies of a folder (given extensions, case ignored)."""
    res = {}
    if not dossier or not os.path.isdir(dossier): return res
    for e in os.listdir(dossier):
        b, x = os.path.splitext(e)
        if x.lower() in extensions and not e.startswith('._'): res.setdefault(b.lower(), os.path.join(dossier, e))
    return res
