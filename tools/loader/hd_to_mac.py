#!/usr/bin/env python3
"""hd_to_mac.py NIVEAU [SORTIE] : convertit les zones d'un niveau de Rayman 3 HD (Xbox 360 : fix, NIVEAU/NIVEAU,
NIVEAU/transit ; .lvl/.ptr gros-boutistes de 32 bits) en zones de DISPOSITION MAC, que le chargeur natif existant
(walk.py, translate.py, port/loader) lit sans changement. Prototype (2026-12-14), lecture seule des données HD.

Écarts corrigés (tools/loader/hd_layouts.py, docs/plan_ameliorations.md §4.5) :
  - noms de mise au point retirés : préfixe de tdstState (80), tdstComport (256), tdstAnim3d (80), TXT_tdstFont (50) ;
    nom de secteur (255 octets à +133 : 3 gardés dans aAlign85, mis à 0), szName de cinématique (256 → 32, tronqué),
    nom de fichier de texture (260 → 128, tronqué) ; 4 octets de fin des triangles de collision (36 → 32) ;
  - en-tête de niveau : chemin de 260 → 1024 octets (zéros ajoutés) ;
  - répertoire du fixe : entrées d'entrée de mise au point 66 → 64, second jeu de polices retiré, liste des vidéos
    264 → 24, poignées de textes du menu 207 → 131 et matériaux du menu 100 → 39 (réordonnés à la forme Mac :
    hd_layouts.TEXTES_MENU_MAC, MATERIAUX_MENU_MAC ; écritures des niveaux dans cette table abandonnées) ;
  - décalages des événements sonores (fixe et niveau, non relogés) recalés ;
  - listes de faces des feuilles d'octree : nombre (u16) écrit petit-boutiste par la HD, retourné ;
  - IA : identifiants de procédures recalés (HD 97 insérée ; HD ≥ 98 → −1) ; les procédures propres à la HD (97,
    877, 878) deviennent la procédure factice 56 (fn_p_stDummy), la fonction HD 451 la fonction factice 58
    (fn_p_stDummyFunction) : vides dans le natif, qui saute l'appel et ses arguments (résultat 0).
Les instances à corriger sont prises dans le .dbg HD (une entrée par allocation, nombre d'éléments compris) ;
le tableau des sons du niveau et les listes d'octree, dans le parcours HD (walk.py ZONE --hd, à lancer avant).
Les mots relogés situés dans un intervalle retiré (matériaux et polices en trop) sont retirés du .ptr.

Sortie : SORTIE/<chemins du jeu> (défaut build/hd_mac/GAMEDATABIN). Données dérivées d'Ubisoft : jamais dans le dépôt.

EN: hd_to_mac.py LEVEL [OUTPUT]: converts the areas of a Rayman 3 HD level (Xbox 360: fix, LEVEL/LEVEL,
LEVEL/transit; 32-bit big-endian .lvl/.ptr) into areas of MAC LAYOUT, which the existing native loader
(walk.py, translate.py, port/loader) reads without change. Prototype (2026-12-14), HD data read-only.

Differences corrected (tools/loader/hd_layouts.py, docs/plan_ameliorations.md §4.5):
  - debug names removed: prefix of tdstState (80), tdstComport (256), tdstAnim3d (80), TXT_tdstFont (50);
    sector name (255 bytes at +133: 3 kept in aAlign85, set to 0), cinematic szName (256 → 32, truncated),
    texture file name (260 → 128, truncated); 4 trailing bytes of the collision triangles (36 → 32);
  - level header: path from 260 → 1024 bytes (zeros added);
  - fix directory: debug input entries 66 → 64, second set of fonts removed, video list 264 → 24, menu text
    handles 207 → 131 and menu materials 100 → 39 (reordered to the Mac shape: hd_layouts.TEXTES_MENU_MAC,
    MATERIAUX_MENU_MAC; level writes into this table abandoned);
  - offsets of the sound events (fix and level, not relocated) realigned;
  - face lists of the octree leaves: count (u16) written little-endian by HD, swapped back;
  - AI: procedure identifiers realigned (HD 97 inserted; HD ≥ 98 → −1); the HD-only procedures (97, 877,
    878) become the dummy procedure 56 (fn_p_stDummy), HD function 451 the dummy function 58
    (fn_p_stDummyFunction): empty in the native build, which skips the call and its arguments (result 0).
The instances to fix are taken from the HD .dbg (one entry per allocation, element count included); the level
sound array and the octree lists, from the HD traversal (walk.py ZONE --hd, to be run before).
Relocated words located in a removed interval (surplus materials and fonts) are removed from the .ptr.

Output: OUTPUT/<game paths> (default build/hd_mac/GAMEDATABIN). Data derived from Ubisoft: never in the repo.
"""
import bisect, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'hd')); import dbg  # noqa: E402
sys.path.insert(0, HERE); import hd_layouts  # noqa: E402
# dossier GAMEDATABIN de Rayman 3 HD (Xbox 360) : variable R3_HD_DATA, sinon la copie de l'étude
# EN: GAMEDATABIN folder of Rayman 3 HD (Xbox 360): R3_HD_DATA variable, else the copy used for the study
SRC = os.environ.get('R3_HD_DATA', os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../RaymanXBLA_Extracted/GAMEDATABIN')))

PREF = {'eST_State': 80, 'eST_Comport': 256, 'eST_Anim3d': 80, 'eST_TxtFont': 50}
# (type .dbg, taille HD, début du retrait dans l'instance, longueur retirée, octets à mettre à 0 avant le retrait)
# EN: (.dbg type, HD size, start of the removal in the instance, removed length, bytes to zero before the removal)
INS = {'eST_Sector': (416, 136, 252, (133, 136)),
       'eST_Cine': (288, 64, 224, (63, 64)),          # szName tronqué à 31 caractères + 0 | EN: szName truncated to 31 characters + 0
       'eST_Texture': (336, 202, 132, (201, 202)),    # a128_cFileName tronqué à 127 + 0 (+2 de remplissage gardés) | EN: a128_cFileName truncated to 127 + 0 (+2 padding bytes kept)
       'eST_ColIndexedTriangles': (36, 32, 4, (32, 32))}   # 4 octets HD en fin (u16, nombre d'arêtes ?) retirés | EN: 4 HD bytes at the end (u16, number of edges?) removed
NODE_TYPE_PROCEDURE = 4
PROC_HD_NOUVELLES = {97, 877, 878}
PROC_MAC_VIDE = 56          # fn_p_stDummy dans la table Mac (vide dans le natif : appel et arguments sautés) | EN: fn_p_stDummy in the Mac table (empty in the native build: call and arguments skipped)
NODE_TYPE_FUNCTION = 3
FUNC_HD_NOUVELLES = {451}   # après la fin de la table Mac (452 entrées, la dernière est la marque de fin) | EN: after the end of the Mac table (452 entries, the last one is the end mark)
FUNC_MAC_VIDE = 58          # fn_p_stDummyFunction (vide dans le natif : résultat 0) | EN: fn_p_stDummyFunction (empty in the native build: result 0)


class Zone:
    def __init__(s, rel):
        s.rel = rel
        lv = open(os.path.join(SRC, rel + '.lvl'), 'rb').read()
        s.head = lv[:4]; s.area = bytearray(lv[4:])
        pt = open(os.path.join(SRC, rel + '.ptr'), 'rb').read()
        n = struct.unpack('>I', pt[:4])[0]; ne = struct.unpack('>I', s.head)[0]
        assert len(pt) == 4 + 8 * n + 16 * ne, rel
        s.ints = list(struct.iter_unpack('>II', pt[4:4 + 8 * n]))         # (zone cible, décalage du mot) | EN: (target area, word offset)
        s.exts = [struct.unpack_from('>IIII', pt, 4 + 8 * n + 16 * i) for i in range(ne)]
        s.dbg = dbg.Dbg(os.path.join(SRC, rel + '.dbg'))
        s.edits = []          # (décalage, -longueur retirée | +longueur insérée) | EN: (offset, -removed length | +inserted length)
        s.orig = bytes(s.area)
        s.moves = {}          # mot relogé déplacé : décalage HD d'origine → [décalages HD de destination] | EN: moved relocated word: original HD offset → [destination HD offsets]
        s.region = None       # (début, fin) : mots relogés d'origine non déplacés de cet intervalle abandonnés | EN: (start, end): unmoved original relocated words of this interval abandoned

    def w(s, o): return struct.unpack_from('>I', s.orig, o)[0]     # valeurs du fichier HD (avant réordonnements) | EN: values of the HD file (before reorderings)

    def instances(s, nom):
        k = [i for i, t in enumerate(s.dbg.types) if t[0] == nom]
        if not k: return []
        sz = s.dbg.types[k[0]][1]
        return [o + j * sz for o, n in s.dbg.par_type[k[0]] if o > 0 for j in range(max(n, 1))]

    def plan_structures(s):
        for nom, p in PREF.items():
            for o in s.instances(nom): s.edits.append((o, -p))
        for nom, (sz, d0, ln, (z0, z1)) in INS.items():
            for o in s.instances(nom):
                s.area[o + z0:o + z1] = bytes(z1 - z0)
                s.edits.append((o + d0, -ln))

    def finish(s):
        s.edits.sort()
        dels = [(o, -d) for o, d in s.edits if d < 0]
        for (a, la), (b, lb) in zip(dels, dels[1:]):
            assert a + la <= b, (s.rel, hex(a), la, hex(b))
        s.starts = [o for o, d in s.edits]
        cum = 0; s.cum = []
        for o, d in s.edits: cum += d; s.cum.append(cum)

    def dest(s, o):
        """Décalages HD où va le mot relogé d'origine o (vide : abandonné).
        EN: HD offsets where the original relocated word o goes (empty: abandoned)."""
        if o in s.moves: return s.moves[o]
        if s.region and s.region[0] <= o < s.region[1]: return []
        return [] if s.removed(o) else [o]

    def removed(s, o):
        k = bisect.bisect_right(s.starts, o) - 1
        return k >= 0 and s.edits[k][1] < 0 and o < s.edits[k][0] - s.edits[k][1]

    def remap(s, o):
        """Décalage HD → décalage Mac. Un décalage dans un intervalle retiré va à sa fin (début de la structure Mac
        pour un nom en préfixe). Une insertion au décalage o est placée AVANT o.

        EN: HD offset → Mac offset. An offset in a removed interval goes to its end (start of the Mac structure for a
        prefixed name). An insertion at offset o is placed BEFORE o."""
        k = bisect.bisect_right(s.starts, o) - 1
        if k < 0: return o
        eo, d = s.edits[k]
        if d < 0 and o < eo - d:                      # dans l'intervalle retiré | EN: in the removed interval
            return eo + (s.cum[k - 1] if k else 0)
        return o + s.cum[k]

    def rebuilt_area(s):
        out = bytearray(); pos = 0
        for o, d in s.edits:
            out += s.area[pos:o]
            if d < 0: pos = o - d
            else: out += bytes(d); pos = o
        out += s.area[pos:]
        return out


def plan_fix(z):
    """Répertoire du fixe HD lu au curseur (même suite que fix_roots de walk.py, tailles HD).
    EN: Directory of the HD fix read at the cursor (same sequence as fix_roots of walk.py, HD sizes)."""
    a = z.area; c = 0x48 + 20
    nlev, ndemo = z.w(c), z.w(c + 4); c += 8
    c += 2 * ndemo * 12 + nlev * 30 + 90; c += 4 - (c & 3)
    c += 4 + 4                                              # nombre de langues, tableau | EN: number of languages, array
    nt = z.w(c); c += 4 + 8 * nt                            # textures et canaux | EN: textures and channels
    c += 6876 + 4                                           # IPT_tdstInput, noms de touches | EN: IPT_tdstInput, key names
    z.edits.append((c + 256, -8)); c += 264                 # entrées de mise au point : 66 → 64 | EN: debug entries: 66 → 64
    nobj = z.w(c); c += 4 + 4 * nobj
    c += 220                                                # RND_tdstRandomStructure
    z.snd = (z.w(c), z.w(c + 4), [z])                       # PLD_g_d_ulFixSoundEventOffsets : nombre, tableau | EN: PLD_g_d_ulFixSoundEventOffsets: count, array
    c += 4 + 4                                              # sons du fixe | EN: sounds of the fix
    nf = a[c + 1]; c += 2
    for i in range(nf): z.edits.append((c + i * 4836, -50))  # nom de 50 octets avant chaque police (absent du .dbg) | EN: 50-byte name before each font (absent from the .dbg)
    c += nf * 4836
    if c & 3: c += 4 - (c & 3)
    d0 = c; nf2 = a[c + 1]; c += 2 + nf2 * 4836
    if c & 3: c += 4 - (c & 3)
    # le second jeu de polices est retiré en entier (avec ses préfixes de nom : retirés d'ici, pas des polices)
    # EN: the second set of fonts is removed entirely (with its name prefixes: removed from here, not from the fonts)
    z.edits = [e for e in z.edits if not (d0 <= e[0] < c)]
    z.edits.append((d0, -(c - d0)))
    nfs = 1                                                 # textures des polices (TXT_g_ucFontState du 1er jeu) | EN: textures of the fonts (TXT_g_ucFontState of the 1st set)
    c += 4 * nfs
    z.edits.append((c + 24, -240)); c += 264                # VID_tdstVideoList 264 → 24
    nm = z.w(c); c += 4 + 40 * nm                           # marqueurs de musique | EN: music markers
    # poignées de textes : la table Mac reprise de la table HD (hd_layouts.TEXTES_MENU_MAC → indice HD)
    # EN: text handles: the Mac table rebuilt from the HD table (hd_layouts.TEXTES_MENU_MAC → HD index)
    for i, j in enumerate(hd_layouts.TEXTES_MENU_MAC): z.area[c + 4 * i:c + 4 * i + 4] = z.orig[c + 4 * j:c + 4 * j + 4]
    z.edits.append((c + 131 * 4, -(207 - 131) * 4)); c += 207 * 4
    # matériaux du menu : même chose, mots relogés (et pointeurs externes des niveaux) déplacés
    # EN: menu materials: same thing, relocated words (and external pointers of the levels) moved
    for i, j in enumerate(hd_layouts.MATERIAUX_MENU_MAC):
        z.area[c + 4 * i:c + 4 * i + 4] = z.orig[c + 4 * j:c + 4 * j + 4]
        z.moves.setdefault(c + 4 * j, []).append(c + 4 * i)
    z.region = (c, c + 100 * 4)
    z.edits.append((c + 39 * 4, -(100 - 39) * 4)); c += 100 * 4
    return c


def plan_level(z):
    z.edits.append((0x48 + 260, 1024 - 260))                # chemin de l'en-tête : 260 → 1024 | EN: header path: 260 → 1024


def sound_offsets(Z, lvl):
    """Décalages des champs d'événements sonores (non relogés : décalages de zone bruts) : fixe
    (PLD_g_d_ulFixSoundEventOffsets) et niveau (PLD_tdstLevelMisc.d_ulSoundEventOffsets ; les ulNbTransitionSoundEvents
    premiers visent la zone de transition). Le tableau du niveau est trouvé par le parcours HD (walk.py --hd).

    EN: Offsets of the sound event fields (not relocated: raw area offsets): fix (PLD_g_d_ulFixSoundEventOffsets) and
    level (PLD_tdstLevelMisc.d_ulSoundEventOffsets; the first ulNbTransitionSoundEvents point into the transition
    area). The level array is found by the HD traversal (walk.py --hd)."""
    import json
    n = 0
    if 0 in Z:
        cnt, tab, _ = Z[0].snd
        for i in range(cnt):
            v = Z[0].w(tab + 4 * i); struct.pack_into('>I', Z[0].area, tab + 4 * i, Z[0].remap(v)); n += 1
    if 1 in Z:
        js = os.path.join(ROOT, 'build', f'loader_claims_hd_{lvl}_{lvl}.json')
        cl = json.load(open(js))['claim']
        k = [int(o) for o, v in cl.items() if v[1] == 'PLD_tdstLevelMisc.d_ulSoundEventOffsets']
        if k:
            z = Z[1]; m = k[0] - 0x30
            nl, nt, d = z.w(m + 0x28), z.w(m + 0x2c), z.w(m + 0x30)
            for i in range(nl + nt):
                tz = Z.get(2) if i < nt else z
                v = z.w(d + 4 * i)
                if tz: struct.pack_into('>I', z.area, d + 4 * i, tz.remap(v)); n += 1
    return n


def octree_counts(z, claims):
    """Listes de faces des feuilles d'octree (COL_tdstOctreeNode.d_xFaceIndexList : u16 nombre, puis index
    compactés) : la HD Xbox écrit le nombre en PETIT-boutiste (tableau d'octets non retourné) ; remis gros-boutiste.

    EN: Face lists of the octree leaves (COL_tdstOctreeNode.d_xFaceIndexList: u16 count, then compacted indices):
    HD Xbox writes the count LITTLE-endian (byte array not swapped); put back big-endian."""
    import json
    if not os.path.exists(claims): return 0
    cl = json.load(open(claims))['claim']
    vus = set()
    for o, v in cl.items():
        if v[1] == 'COL_tdstOctreeNode.d_xFaceIndexList':
            t = z.w(int(o))
            if t not in vus:
                vus.add(t); z.area[t], z.area[t + 1] = z.orig[t + 1], z.orig[t]
    return len(vus)


def ai_ids(z):
    """Recalage des identifiants de procédures dans les nœuds d'IA (localisés par le .dbg).
    EN: Realignment of the procedure identifiers in the AI nodes (located by the .dbg)."""
    n = 0
    for o in z.instances('eST_NodeInterpret'):
        t = z.area[o + 7]
        if t == NODE_TYPE_PROCEDURE:
            p = struct.unpack_from('>i', z.area, o)[0]
            q = PROC_MAC_VIDE if p in PROC_HD_NOUVELLES else p - 1 if p > 97 else p
            if q != p: struct.pack_into('>i', z.area, o, q); n += 1
        elif t == NODE_TYPE_FUNCTION:
            p = struct.unpack_from('>i', z.area, o)[0]
            if p in FUNC_HD_NOUVELLES: struct.pack_into('>i', z.area, o, FUNC_MAC_VIDE); n += 1
    return n


def main():
    lvl = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'build', 'hd_mac', 'GAMEDATABIN')
    rels = ['fix', f'{lvl}/{lvl}', f'{lvl}/transit']
    Z = {}
    for zid, rel in enumerate(rels):
        if not os.path.exists(os.path.join(SRC, rel + '.lvl')): continue
        if os.path.getsize(os.path.join(SRC, rel + '.lvl')) <= 4:     # transition vide (un mot nul, sans .ptr) | EN: empty transition (a null word, without .ptr)
            os.makedirs(os.path.dirname(os.path.join(out, rel)), exist_ok=True)
            open(os.path.join(out, rel + '.lvl'), 'wb').write(open(os.path.join(SRC, rel + '.lvl'), 'rb').read())
            continue
        z = Zone(rel); z.id = zid; Z[zid] = z
        z.plan_structures()
        if zid == 0: plan_fix(z)
        if zid == 1: plan_level(z)
        print(f'{rel} : {ai_ids(z)} identifiants de procédures recalés')
        cj = os.path.join(ROOT, 'build', f'loader_claims_hd_{rel.replace("/", "_")}.json')
        print(f'{rel} : {octree_counts(z, cj)} listes de faces d\'octree (nombre retourné)')
        z.finish()
    print(f'{sound_offsets(Z, lvl)} décalages d\'événements sonores recalés')
    for zid, z in Z.items():
        area = z.rebuilt_area()
        ints, dropped = [], 0
        for tz, o in z.ints:
            v = z.w(o); nv = Z[tz].remap(v) if tz in Z else v
            for o2 in z.dest(o):
                no = z.remap(o2)
                struct.pack_into('>I', area, no, nv)
                ints.append((tz, no))
            if not z.dest(o): dropped += 1
        exts = []
        for o, oz, to, tz in z.exts:          # mot écrit dans la zone oz, cible to dans tz | EN: word written in area oz, target to in tz
            dz = Z.get(oz)
            # les niveaux HD écrivent dans la table des matériaux du menu du fixe (pas le Mac) : écritures abandonnées
            # EN: the HD levels write into the menu material table of the fix (not the Mac): writes abandoned
            ds = [] if dz and dz.region and dz.region[0] <= o < dz.region[1] else dz.dest(o) if dz else [o]
            if not ds: dropped += 1
            for o2 in ds:
                exts.append((dz.remap(o2) if dz else o2, oz, Z[tz].remap(to) if tz in Z else to, tz))
        ints.sort(key=lambda x: x[1])
        os.makedirs(os.path.dirname(os.path.join(out, z.rel)), exist_ok=True)
        with open(os.path.join(out, z.rel + '.lvl'), 'wb') as f:
            f.write(struct.pack('>I', len(exts))); f.write(area)
        with open(os.path.join(out, z.rel + '.ptr'), 'wb') as f:
            f.write(struct.pack('>I', len(ints)))
            for t, o in ints: f.write(struct.pack('>II', t, o))
            for e in exts: f.write(struct.pack('>IIII', *e))
        print(f'{z.rel} : {len(z.area)} → {len(area)} octets ; {len(ints)} pointeurs, {len(exts)} externes, '
              f'{dropped} retirés ; {sum(1 for e in z.edits if e[1] < 0)} retraits, '
              f'{sum(1 for e in z.edits if e[1] > 0)} insertions')


if __name__ == '__main__':
    main()
