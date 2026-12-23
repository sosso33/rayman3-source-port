"""Lecture des fichiers .dbg de Rayman 3 HD (PS3, NPUB30714) : carte typée des allocations d'une zone .lvl HD.

Format (petit-boutiste, contrairement au .lvl/.ptr HD qui sont gros-boutistes) — voir docs/format_dbg_hd.md :
  en-tête 0x18 : u32 nb_types (242), u32 off_types (0x18), u32 off_index (0xb70), u32 off_donnees (0x1300),
                 u32 off_chaines, u32 fin_chaines
  types   : nb_types × (u32 taille, u32 alignement, u32 décalage du nom dans la table de chaînes)  — « eST_* »
  index   : nb_types × (u32 début en octets dans les données, u32 nombre d'entrées)
  données : entrées de 8 octets (u32 décalage dans la zone, u32 nombre d'éléments)
  chaînes : noms des types séparés par 0 (le dernier sans 0), puis 4 octets (somme de contrôle ?).
Le décalage d'une entrée est relatif à la ZONE (le .lvl sans son premier mot, comme MNC et walk.py).

Usage :
  dbg.py FICHIER.dbg                 résumé par type (taille, alignement, entrées, éléments)
  dbg.py FICHIER.dbg --liste         toutes les entrées triées par décalage (décalage, type, éléments, octets)
  dbg.py FICHIER.dbg --json SORTIE   JSON {types:[...], entrees:[[décalage, type, n], ...]}
  dbg.py --tout [--json-dir DIR]     tous les .dbg du jeu HD (résumé ; JSON par fichier si --json-dir)
  dbg.py --resume SORTIE             JSON {fichier: {type: [entrées, éléments]}} de tous les .dbg (compact)
  dbg.py --tailles                   tailles eST_* (fix.dbg) comparées aux structures C (build/loader_layouts.json,
                                     i386, = 32 bits Mac) par nom normalisé

EN: Reading of the Rayman 3 HD .dbg files (PS3, NPUB30714): typed map of the allocations of an HD .lvl area.

Format (little-endian, unlike the HD .lvl/.ptr which are big-endian) — see docs/format_dbg_hd.md:
  header 0x18: u32 nb_types (242), u32 off_types (0x18), u32 off_index (0xb70), u32 off_donnees (0x1300),
               u32 off_chaines, u32 fin_chaines
  types  : nb_types × (u32 size, u32 alignment, u32 offset of the name in the string table)  — "eST_*"
  index  : nb_types × (u32 start in bytes within the data, u32 number of entries)
  data   : 8-byte entries (u32 offset in the area, u32 number of elements)
  strings: type names separated by 0 (the last one without 0), then 4 bytes (checksum?).
The offset of an entry is relative to the AREA (the .lvl without its first word, like MNC and walk.py).

Usage:
  dbg.py FILE.dbg                    summary per type (size, alignment, entries, elements)
  dbg.py FILE.dbg --liste            all entries sorted by offset (offset, type, elements, bytes)
  dbg.py FILE.dbg --json OUTPUT      JSON {types:[...], entrees:[[offset, type, n], ...]}
  dbg.py --tout [--json-dir DIR]     all the .dbg of the HD game (summary; one JSON per file if --json-dir)
  dbg.py --resume OUTPUT             JSON {file: {type: [entries, elements]}} of all the .dbg (compact)
  dbg.py --tailles                   eST_* sizes (fix.dbg) compared with the C structures
                                     (build/loader_layouts.json, i386, = 32-bit Mac) by normalized name
"""
import sys, os, struct, json

HD = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../Rayman 3 HD (Trial)/NPUB30714_dec/USRDIR/GamedataBIN'))


class Dbg:
    def __init__(self, chemin):
        self.chemin = chemin
        d = open(chemin, 'rb').read()
        n, ot, oi, od, os_, fs = struct.unpack_from('<6I', d, 0)
        if ot != 0x18 or oi != ot + 12 * n or od != oi + 8 * n or os_ > len(d) or (os_ - od) % 8:
            raise ValueError(f'{chemin} : en-tête .dbg inattendu')
        self.types = []          # [(nom, taille, alignement)] | EN: [(name, size, alignment)]
        for i in range(n):
            t, a, no = struct.unpack_from('<3I', d, ot + 12 * i)
            e = d.find(b'\0', os_ + no, fs)
            e = fs if e < 0 else e      # dernier nom : sans 0 final, borné par fin_chaines | EN: last name: without final 0, bounded by fin_chaines
            nm = d[os_ + no:e].decode('latin1')
            k = 0
            while k < len(nm) and (nm[k].isalnum() or nm[k] == '_'):
                k += 1
            self.types.append((nm[:k], t, a))      # dernier nom parfois suivi d'octets hors table | EN: last name sometimes followed by bytes outside the table
        self.par_type = []       # [[(décalage, n)]] dans l'ordre du fichier | EN: [[(offset, n)]] in file order
        for i in range(n):
            deb, cnt = struct.unpack_from('<2I', d, oi + 8 * i)
            p = od + deb
            self.par_type.append([struct.unpack_from('<2I', d, p + 8 * k) for k in range(cnt)])
        tot = sum(len(x) for x in self.par_type)
        if od + 8 * tot != os_:
            raise ValueError(f'{chemin} : {tot} entrées, données de {os_ - od} octets')

    def entrees(self):
        """[(décalage, nom du type, n, octets)] triées par décalage.
        EN: [(offset, type name, n, bytes)] sorted by offset."""
        r = []
        for i, lst in enumerate(self.par_type):
            nom, t, _ = self.types[i]
            for off, cnt in lst:
                r.append((off, nom, cnt, t * cnt))
        r.sort()
        return r

    def resume(self):
        return [(nom, t, a, len(self.par_type[i]), sum(c for _, c in self.par_type[i]))
                for i, (nom, t, a) in enumerate(self.types)]

    def json(self):
        return {'fichier': os.path.relpath(self.chemin, HD) if self.chemin.startswith(HD) else self.chemin,
                'types': [{'nom': n, 'taille': t, 'align': a} for n, t, a in self.types],
                'entrees': [[o, n, c] for o, n, c, _ in self.entrees()]}


def tous():
    r = [os.path.join(HD, 'fix.dbg')]
    for dd in sorted(os.listdir(HD)):
        p = os.path.join(HD, dd)
        if os.path.isdir(p):
            r += [os.path.join(p, f) for f in sorted(os.listdir(p)) if f.endswith('.dbg') and not f.startswith('._')]
    return r


def tailles():
    import re
    racine = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
    L = json.load(open(os.path.join(racine, 'build', 'loader_layouts.json')))
    idx = {}
    for k, v in L.items():
        if '(' in k:
            continue
        n = re.sub(r'^(struct|union)\s+', '', k)
        b = re.sub(r'^(tdst|tdx|tde)', '', re.sub(r'^[A-Z0-9]+_', '', n)).rstrip('_').lower()
        idx.setdefault(b, []).append((n, v[0]))
    egal, diff, sans = [], [], []
    for nom, t, _ in Dbg(os.path.join(HD, 'fix.dbg')).types:
        c = idx.get(nom[4:].lower(), [])
        if not c:
            sans.append(nom)
        elif any(x[1] == t for x in c):
            egal.append(nom)
        else:
            diff.append((nom, t, c))
    print(f'{len(egal)} types de même taille, {len(diff)} différents, {len(sans)} sans structure C du même nom')
    for nom, t, c in diff:
        print(f'  {nom:28} HD {t:5}   C : ' + ', '.join(f'{n} {sz}' for n, sz in c))


def main(a):
    if '--tailles' in a:
        return tailles()
    if '--resume' in a:
        r = {}
        for f in tous():
            g = Dbg(f)
            r[os.path.relpath(f, HD)] = {n: [ne, nel] for n, _, _, ne, nel in g.resume() if ne}
        r['_types'] = {n: [t, al] for n, t, al in Dbg(tous()[0]).types}
        json.dump(r, open(a[a.index('--resume') + 1], 'w'), separators=(',', ':'))
        return
    if '--tout' in a:
        jd = a[a.index('--json-dir') + 1] if '--json-dir' in a else None
        for f in tous():
            g = Dbg(f)
            e = g.entrees()
            print(f'{os.path.relpath(f, HD):32} {len(e):7} entrées, {len({n for _, n, _, _ in e}):3} types')
            if jd:
                os.makedirs(jd, exist_ok=True)
                out = os.path.join(jd, os.path.relpath(f, HD).replace('/', '__').replace('.dbg', '.json'))
                json.dump(g.json(), open(out, 'w'), separators=(',', ':'))
        return
    g = Dbg(a[0])
    if '--json' in a:
        json.dump(g.json(), open(a[a.index('--json') + 1], 'w'), separators=(',', ':'))
    elif '--liste' in a:
        for o, n, c, b in g.entrees():
            print(f'{o:08x} {n:40} x{c:<6} {b}')
    else:
        print(f'{"type":44} taille align entrées éléments')
        for nom, t, al, ne, nel in g.resume():
            if ne or '--vides' in a:
                print(f'{nom:44} {t:6} {al:5} {ne:7} {nel:8}')


if __name__ == '__main__':
    main(sys.argv[1:])
