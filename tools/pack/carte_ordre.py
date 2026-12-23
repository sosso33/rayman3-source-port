#!/usr/bin/env python3
"""carte_ordre.py --data=DOSSIER [--variante=V] ZONE... SORTIE.json : carte de retournement des octets des zones
(.lvl) d'un niveau, tirée du traducteur de référence (tools/loader/translate.py).

Pour chaque zone : la liste des intervalles (décalage dans la zone, taille 2, 4 ou 8) dont l'ordre des octets dépend
de la plate-forme, soit exactement ceux que translate.py retourne quand il lit un fichier gros-boutiste :
  - champs scalaires de plus d'un octet et mots pointeurs des instances typées (unités recopiées) ;
  - champs inconnus (aUnknown, aPad…) et fin des unions au-delà du membre retenu : par mot de 4 aligné ;
  - vrac (tampon de la zone hors instances) : scalaires typés selon leur taille, mots de 4 alignés sans type ;
  - variables de conception (tampons réagencés, translate.tr_dsg) : selon le type de chaque variable ;
  - en tête des listes de faces de l'octree (tableaux d'octets) : le nombre de 16 bits, que le jeu lit dans l'ordre
    des données (COL_M_xOctreeNbFaces) ; invisible dans l'image native, révélé par l'aller-retour.
Appliquer cette carte à un fichier d'un ordre donne le fichier de l'autre ordre ; translate.py relit alors le
résultat en une image native identique (contrôle de tools/pack/niveaux.py).

Lancé dans un processus à part par tools/pack/niveaux.py : translate.py lit ses options dans sys.argv au chargement.
Les zones sont données dans l'ordre du jeu (fix, puis transit, puis le niveau) : les pointeurs entre zones en ont
besoin. Données d'Ubisoft lues seulement ; la carte ne contient que des décalages.

EN: carte_ordre.py --data=DIR [--variante=V] ZONE... OUTPUT.json: byte swapping map of the areas (.lvl) of a
level, taken from the reference translator (tools/loader/translate.py).

For each area: the list of intervals (offset in the area, size 2, 4 or 8) whose byte order depends on the
platform, that is, exactly those translate.py swaps when it reads a big-endian file:
  - scalar fields of more than one byte and pointer words of the typed instances (copied units);
  - unknown fields (aUnknown, aPad…) and end of unions beyond the retained member: by aligned words of 4;
  - bulk data (area buffer outside instances): typed scalars according to their size, aligned words of 4
    without type;
  - design variables (rearranged buffers, translate.tr_dsg): according to the type of each variable;
  - at the head of the octree face lists (byte arrays): the 16-bit number, which the game reads in data order
    (COL_M_xOctreeNbFaces); invisible in the native image, revealed by the round trip.
Applying this map to a file of one order gives the file of the other order; translate.py then rereads the
result into an identical native image (check of tools/pack/niveaux.py).

Run in a separate process by tools/pack/niveaux.py: translate.py reads its options in sys.argv at load time.
The areas are given in game order (fix, then transit, then the level): the pointers between areas need it.
Ubisoft data only read; the map contains only offsets.
"""
import json, os, runpy, sys

HERE = os.path.dirname(os.path.abspath(__file__))
TRANSLATE = os.path.join(HERE, '..', 'loader', 'translate.py')


def main():
    opts = [a for a in sys.argv[1:] if a.startswith('--')]
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    zones_rel, out = args[:-1], args[-1]
    sys.argv = ['translate.py'] + opts            # options lues par translate.py au chargement | EN: options read by translate.py at load time
    T = runpy.run_path(TRANSLATE, run_name='translate_lib')
    Zone = T['Zone']
    rec = {}                                      # id de zone → {décalage: taille} | EN: area id → {offset: size}
    octree = {}                                   # id de zone → débuts des listes de faces (nombre u16) | EN: area id → starts of the face lists (u16 count)

    def note(z, off, size):
        if size > 1 and 0 <= off and off + size <= z.n:
            rec.setdefault(z.id, {})[off] = size

    orig_tr, orig_unk, orig_bulk = Zone.tr, Zone.tr_unknown, Zone.build_bulk

    def tr(s, t32, tN, fo, buf, no, ctx):
        p = s.T.parse(t32)
        if p[0] in ('ptr', 'fn'): note(s, fo, 4)
        elif p[0] == 'sc' and p[1] > 1: note(s, fo, p[1])
        return orig_tr(s, t32, tN, fo, buf, no, ctx)

    def tr_unknown(s, f, n, buf, no, ctx):
        for k in range(n):                        # même règle que translate.py : mots de 4 alignés du champ | EN: same rule as translate.py: aligned words of 4 of the field
            if (f + k) % 4 == 0 and k + 4 <= n: note(s, f + k, 4)
        return orig_unk(s, f, n, buf, no, ctx)

    def build_bulk(s):
        sw = s.swap; s.swap = True                # liste des retournements calculée quel que soit l'ordre du fichier | EN: list of swaps computed whatever the order of the file
        try: orig_bulk(s)
        finally: s.swap = sw
        for off, size in s.swaps: note(s, off, size)

    orig_dsg = Zone.tr_dsg

    def tr_dsg(s, L, st, no):
        """Variables de conception (tampon réagencé) : même lecture que translate.tr_dsg.
        EN: Design variables (rearranged buffer): same reading as translate.tr_dsg."""
        D = s._dsg_ptr()
        for v in L['vars']:
            f = st + v['off32']; tid = v['tid']
            if f >= s.n or v['sizeN'] == 0: continue
            if tid in (3, 4): note(s, f, 2)
            elif tid in (5, 6, 7, 12, 21): note(s, f, 4)
            elif tid == 8:
                for k in range(3): note(s, f + 4 * k, 4)
            elif tid in D: note(s, f, 4)
            elif 24 <= tid <= 34:
                note(s, f, 4)
                for k in range(3 * v['nel'] if tid == 26 else v['nel']):
                    fe = f + 8 + 4 * k
                    if fe + 4 > s.n: break
                    note(s, fe, 4)
        return orig_dsg(s, L, st, no)         # tdstList (9) : par tr, relevé plus haut | EN: tdstList (9): by tr, recorded above

    Zone.tr, Zone.tr_unknown, Zone.build_bulk, Zone.tr_dsg = tr, tr_unknown, build_bulk, tr_dsg
    zones = {}
    Z = [Zone(r, zones) for r in zones_rel]
    for z in Z:
        z.build_bulk(); z.build_arena()
        # tableaux d'octets qui commencent par un nombre de 16 bits lu dans l'ordre des données :
        # COL_tdstOctreeNode.d_xFaceIndexList (COL_M_xOctreeNbFaces, src/col/col.h ; index compactés octet par octet)
        # EN: byte arrays that start with a 16-bit number read in data order:
        # COL_tdstOctreeNode.d_xFaceIndexList (COL_M_xOctreeNbFaces, src/col/col.h; indices compacted byte by byte)
        octree.setdefault(z.id, sorted(v for v, es in z.G['ARRAYS'].items()
                                       if any(c == 'COL_tdstOctreeNode.d_xFaceIndexList' for t, n, c in es)))
    res = {}
    for z in Z:
        m = sorted(rec.get(z.id, {}).items())
        # contrôle : aucun recouvrement entre intervalles
        # EN: check: no overlap between intervals
        for (a, la), (b, lb) in zip(m, m[1:]):
            if a + la > b: sys.exit(f'{z.rel} : retournements qui se recouvrent en {a:#x} ({la}) et {b:#x} ({lb})')
        snd = []                                  # décalages bruts (non relogés) vers la zone elle-même | EN: raw (non-relocated) offsets to the area itself
        if z.id == 1 and 'PLD_tdstLevelMisc' in z.G['ROOTS']:
            mi = z.G['ROOTS']['PLD_tdstLevelMisc']; nl, nt, d = z.w(mi + 0x28), z.w(mi + 0x2c), z.w(mi + 0x30)
            snd = [d + 4 * i for i in range(nt, nl + nt)]   # les nt premiers visent la transition | EN: the first nt point into the transition
        elif z.id == 0:
            c = [o for o, v in z.G['claim'].items() if v == ('typé', 'racine', 'unsigned int[]')]
            if c: snd = [z.w(c[0]) + 4 * i for i in range(z.w(c[0] - 4))]
        oc = octree.get(z.id, [])
        mm = dict(m)
        for v in oc:
            if any(mm.get(v + k) for k in range(2)) : sys.exit(f'{z.rel} : nombre d\'octree déjà retourné en {v:#x}')
        res[z.rel] = dict(id=z.id, ordre=z.bo, taille=z.n, retournements=m, nombres_octree=oc, decalages_sons=snd)
    json.dump(res, open(out, 'w'))


if __name__ == '__main__':
    main()
