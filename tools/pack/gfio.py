"""gfio.py : images GF du jeu (lecture, écriture avec mipmaps) et préparation des textures importées.

Format GF (tools/donnees/gf.py, identique sur Mac et PC, petit-boutiste partout) : u32 format (888 ou 8888),
u32 largeur, u32 hauteur, u8 octets par point (3 ou 4), u8 nombre de niveaux, u8 marqueur de répétition ; puis, pour
chaque canal (B, G, R, A), les points de TOUTE la chaîne de niveaux (niveau 0 d'abord), codés par répétitions :
« marqueur, valeur, nombre » ou un octet seul. Chaîne complète jusqu'à 1 × 1 dans les données Mac et PC.

Préparation d'une texture importée (Xbox, HD, packs), comme les textures du Mac :
  - orientation : celle qui ressemble le plus à la texture d'origine réduite (quelques DDS HD sont retournées) ;
  - remplissage des points transparents (alpha nul) par les couleurs voisines (le Mac l'a fait sur 108 textures :
    pas de liseré sombre au filtrage ni dans les mipmaps) : pyramide « tirer-pousser », limitée à une lisière autour
    des points visibles ; plus loin, les couleurs de la source restent (certaines textures sont dessinées en opaque et
    montrent ce qui est sous l'alpha nul : fond de pierre du menu, menupc\\mnu_gen) ;
  - mipmaps calculées par moyenne de 2 × 2 (couleur et alpha séparément, comme les données d'origine).
"""
import os, re, struct, sys

from PIL import Image, ImageChops, ImageFilter, ImageStat

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'donnees'))
import gf as _gf  # noqa: E402


def lire(data):
    """GF → (image RGBA du niveau 0, octets par point)."""
    g = _gf.decode(data)
    w, h, bpp = g['w'], g['h'], g['bpp']; px = g['data'][:w * h * bpp]
    if bpp == 4: return Image.frombytes('RGBA', (w, h), px, 'raw', 'BGRA'), 4
    if bpp == 3: return Image.frombytes('RGB', (w, h), px, 'raw', 'BGR').convert('RGBA'), 3
    if bpp == 2:
        v = struct.unpack('<%dH' % (w * h), px); im = Image.new('RGBA', (w, h))
        im.putdata([((x >> 7) & 0xf8, (x >> 2) & 0xf8, (x << 3) & 0xf8, 255 if x & 0x8000 else 0) for x in v])
        return im, 2
    pal = g['pal']; im = Image.new('RGBA', (w, h))
    im.putdata([(pal[4 * i + 2], pal[4 * i + 1], pal[4 * i], pal[4 * i + 3]) for i in px])
    return im, 1


def chaine(im):
    """Niveaux 0..n (jusqu'à 1 × 1), moyenne 2 × 2 de la couleur et de l'alpha séparément."""
    out = [im]; rgb, a = im.convert('RGB'), im.getchannel('A')
    w, h = im.size
    while w > 1 or h > 1:
        w, h = max(1, w // 2), max(1, h // 2)
        rgb = rgb.resize((w, h), Image.BOX); a = a.resize((w, h), Image.BOX)
        lv = rgb.convert('RGBA'); lv.putalpha(a); out.append(lv)
    return out


_RUN = re.compile(rb'(.)\1{3,}', re.S)


def _rle(plane, mk):
    """Codage par répétitions : suites de 4 octets égaux ou plus → (mk, valeur, nombre ≤ 255) ; octet mk isolé →
    (mk, mk, 1) ; le reste tel quel."""
    out = bytearray(); pos = 0; esc = bytes((mk,)); esc3 = bytes((mk, mk, 1))
    for m in _RUN.finditer(plane):
        out += plane[pos:m.start()].replace(esc, esc3)
        v = plane[m.start()]; n = m.end() - m.start()
        while n > 0:
            k = min(n, 255); out += bytes((mk, v, k)); n -= k
        pos = m.end()
    out += plane[pos:].replace(esc, esc3)
    return out


def ecrire(im, bpp):
    """Image RGBA → GF (bpp 3 : 888 sans alpha ; 4 : 8888), chaîne de mipmaps complète."""
    levels = chaine(im)
    chans = 'BGRA'[:bpp]
    planes = []
    for c in chans:
        planes.append(b''.join(lv.getchannel(c).tobytes() for lv in levels))
    # marqueur : la valeur d'octet la moins fréquente (comme les fichiers d'origine, qui en choisissent une rare)
    counts = [sum(p.count(bytes((b,))) for p in planes) for b in range(256)]
    mk = min(range(256), key=lambda b: counts[b])
    body = b''.join(_rle(p, mk) for p in planes)
    w, h = im.size
    return struct.pack('<IIIBBB', 8888 if bpp == 4 else 888, w, h, bpp, len(levels), mk) + body


LISIERE = 8   # points (niveau 0) recolorés au-delà du bord visible : de quoi couvrir les mipmaps proches


def remplir_transparent(im, lisiere=LISIERE):
    """Points d'alpha nul à moins de « lisiere » points (environ) d'un point visible recolorés par les voisins
    (pyramide tirer-pousser) ; points visibles et points d'alpha nul plus éloignés inchangés."""
    a = im.getchannel('A')
    if a.getextrema()[0] > 0: return im                     # aucun point transparent
    if a.getextrema()[1] == 0: return im                    # tout transparent : rien à prolonger
    mask = a.point(lambda v: 255 if v > 0 else 0)
    base = im.convert('RGB').convert('RGBA'); base.putalpha(mask)
    pyr = [base]
    while pyr[-1].size != (1, 1):
        w, h = pyr[-1].size
        pyr.append(pyr[-1].resize((max(1, w // 2), max(1, h // 2)), Image.BOX))   # moyenne prémultipliée
    cur = pyr[-1]
    for lv in reversed(pyr[:-1]):
        up = cur.resize(lv.size, Image.BILINEAR); up.putalpha(255)
        cur = Image.alpha_composite(up, lv)
    out = cur.convert('RGB').convert('RGBA'); out.putalpha(a)
    # lisière : cases de lisiere × lisiere contenant un point visible, élargies d'une case
    w, h = im.size; cw, ch = max(1, w // lisiere), max(1, h // lisiere)
    pres = mask.resize((cw, ch), Image.BOX).point(lambda v: 255 if v > 0 else 0).filter(ImageFilter.MaxFilter(3))
    garde = ImageChops.lighter(mask, ImageChops.invert(pres.resize((w, h), Image.NEAREST)))   # visible ou loin
    vis = Image.composite(im, out, garde)                   # couleurs d'origine là où alpha > 0 et loin du bord
    return vis


def _ecart(a, b):
    return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean[:3]) / 3


def premultiplie(im):
    """Couleur × alpha (RGB) : ce que voit le jeu ; les couleurs cachées sous l'alpha nul n'y comptent pas."""
    a = im.getchannel('A')
    return ImageChops.multiply(im.convert('RGB'), Image.merge('RGB', (a, a, a)))


def ecart_local(a, b, grille=16):
    """Plus grand écart moyen (sur 255) des cases d'une grille × grille : une petite zone redessinée (étiquettes de
    touches du PC à la place de celles du Mac) passe sous l'écart moyen de toute l'image."""
    d = ImageChops.difference(a.convert('RGB'), b.convert('RGB'))
    w, h = d.size; m = 0.0
    for j in range(grille):
        for i in range(grille):
            box = (i * w // grille, j * h // grille, max(i * w // grille + 1, (i + 1) * w // grille),
                   max(j * h // grille + 1, (j + 1) * h // grille))
            m = max(m, sum(ImageStat.Stat(d.crop(box)).mean[:3]) / 3)
    return m


def orienter(im, ref):
    """im retournée verticalement si elle ressemble ainsi davantage à ref (couleurs prémultipliées, à la taille de
    ref). Rend (image, retournée ?, écart moyen sur 255, écart local sur 255 : ecart_local)."""
    r = premultiplie(ref)
    def red(x): return premultiplie(x.resize(ref.size, Image.BOX))
    i0, i1 = red(im), red(im.transpose(Image.FLIP_TOP_BOTTOM))
    d0 = _ecart(i0, r); d1 = _ecart(i1, r)
    if d1 + 0.5 < d0: return im.transpose(Image.FLIP_TOP_BOTTOM), True, d1, ecart_local(i1, r)
    return im, False, d0, ecart_local(i0, r)


def a_alpha(im):
    return im.getchannel('A').getextrema()[0] < 255
