"""Traducteur DE RÉFÉRENCE d'une zone (.lvl/.ptr, 32 bits, Mac gros-boutiste ou PC petit-boutiste avec --pc ; ordre
des octets détecté par walk.py sur le fichier, walk.E / walk.BO) vers la disposition native 64 bits
petit-boutiste (arm64), stratégie hybride (b) de l'étude (docs/portage_natif.md, « Chargeur natif : étude ») :

- le tampon de la zone reste : le vrac (sommets, index, clés…) y garde son décalage et y est retourné selon le type
  de ses éléments quand walk.py le connaît (sinon par mot de 4, compté) ;
- chaque instance typée par walk.py dont la disposition native diffère de la disposition 32 bits (toutes celles qui
  ont un pointeur), et chaque mot pointeur isolé (tableaux T**), est recopiée en disposition native dans une arène
  qui suit le tampon ; ses octets dans le tampon sont mis à zéro ;
- table de correspondance décalage du fichier → adresse native : dans une unité recopiée, traduction champ par champ
  (décalage natif du même champ) ; ailleurs, base de la zone + décalage. Tous les pointeurs relogés sont reciblés,
  vers le fixe (et la transition) pour un niveau.

Espace simulé : zone z à l'adresse (z + 1) << 36 ; arène de la zone juste après son tampon (aligné sur 16).

Auto-vérification : relecture de chaque champ natif (scalaire = valeur du fichier ; pointeur = adresse native de la
traduction de sa cible) et retraduction de l'image native vers 32 bits dans l'ordre du fichier (= la zone, sauf
mots listés). Option --snap DOSSIER : compare la zone relogée par le .ptr à la mémoire de l'instantané rppc.

  python3 tools/loader/translate.py fix
  python3 tools/loader/translate.py --pc intro_15/intro_15      (données PC : aucun retournement)
  python3 tools/loader/translate.py intro_15/intro_15 [--snap $R3ENV/snap/01012a90_0]

Entrées : walk.py (importé tel quel par runpy, sys.argv réglé ; schéma compris), build/loader_layouts.json (i386) et
build/loader_layouts_arm64.json (native_layouts.py). Sortie : build/loader_translate_<zone>.json (mesures).

EN: REFERENCE translator of an area (.lvl/.ptr, 32 bits, big-endian Mac or little-endian PC with --pc; byte order
detected by walk.py on the file, walk.E / walk.BO) to the little-endian 64-bit native layout (arm64), hybrid
strategy (b) of the study (docs/portage_natif.md, « Chargeur natif : étude »):

- the area buffer stays: the bulk data (vertices, indices, keys…) keeps its offset there and is swapped there
  according to the type of its elements when walk.py knows it (otherwise by words of 4, counted);
- each instance typed by walk.py whose native layout differs from the 32-bit layout (all those that have a
  pointer), and each isolated pointer word (T** arrays), is copied in native layout into an arena that follows
  the buffer; its bytes in the buffer are zeroed;
- mapping table file offset → native address: in a copied unit, field-by-field translation (native offset of
  the same field); elsewhere, area base + offset. All relocated pointers are retargeted, to the fix (and the
  transition) for a level.

Simulated space: area z at address (z + 1) << 36; arena of the area just after its buffer (aligned on 16).

Self-check: rereading of each native field (scalar = file value; pointer = native address of the translation
of its target) and retranslation of the native image to 32 bits in file order (= the area, except listed
words). Option --snap DIR: compares the area relocated by the .ptr with the memory of the rppc snapshot.

  python3 tools/loader/translate.py fix
  python3 tools/loader/translate.py --pc intro_15/intro_15      (PC data: no swapping)
  python3 tools/loader/translate.py intro_15/intro_15 [--snap $R3ENV/snap/01012a90_0]

Inputs: walk.py (imported as is by runpy, sys.argv set; schema included), build/loader_layouts.json (i386) and
build/loader_layouts_arm64.json (native_layouts.py). Output: build/loader_translate_<zone>.json
(measurements)."""
import sys, os, io, json, struct, runpy, bisect, collections, re, types, contextlib, time
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment

HERE = os.path.dirname(os.path.abspath(__file__)); BUILD = os.path.normpath(os.path.join(HERE, '..', '..', 'build'))
WALK = os.path.join(HERE, 'walk.py')
# cible native : arm64 (défaut), x86_64, armv7 (Vita, pointeurs de 4 octets) ; même règle que r3_loader.c
# EN: native target: arm64 (default), x86_64, armv7 (Vita, 4-byte pointers); same rule as r3_loader.c
CIBLE = next((a.split('=', 1)[1] for a in sys.argv[1:] if a.startswith('--cible=')), 'arm64')
P = 4 if CIBLE == 'armv7' else 8                 # sizeof(void *) de la cible | EN: sizeof(void *) of the target
PF = '<I' if P == 4 else '<Q'                  # format d'un pointeur natif | EN: format of a native pointer
N = json.load(open(os.path.join(BUILD, f'loader_layouts_{CIBLE}.json')))   # native_layouts.py
SCN = {'char': 1, 'signed char': 1, 'unsigned char': 1, '_Bool': 1, 'short': 2, 'unsigned short': 2, 'int': 4,
       'unsigned int': 4, 'long': P, 'unsigned long': P, 'float': 4, 'double': 8, 'long long': 8,
       'unsigned long long': 8}
SIGNED = {'char', 'signed char', 'short', 'int', 'long', 'long long'}
UNKNOWN_NAMES = re.compile(r'^(a?Unknown|aPad|a_?ucUnknown|aUnk|pad|a_?cPad)', re.I)
ZBASE = lambda z: (z + 1) << (27 if P == 4 else 36)   # adresses simulées : 32 bits sur armv7 | EN: simulated addresses: 32 bits on armv7
VERB = '-v' in sys.argv
PC = '--pc' in sys.argv          # données PC (walk.py --pc) ; l'ordre des octets vient du fichier, pas de l'option | EN: PC data (walk.py --pc); the byte order comes from the file, not from the option
HD = '--hd' in sys.argv          # Rayman 3 HD Xbox 360 (walk.py --hd), prototype
DATA = next((a for a in sys.argv[1:] if a.startswith('--data=')), None)   # autre dossier GAMEDATABIN (walk.py) | EN: other GAMEDATABIN folder (walk.py)
VARIANTE = next((a for a in sys.argv[1:] if a.startswith('--variante=')), None)   # variante imposée (walk.py) | EN: forced variant (walk.py)


# ---- walk.py ----------------------------------------------------------------------------------------------------
class _Main(types.ModuleType):
    """Module __main__ de substitution pour le second parcours : les fonctions du schéma (ia.py) lisent
    __main__.field, PTR, AREA_ID, M.

    EN: Substitute __main__ module for the second traversal: the schema functions (ia.py) read
    __main__.field, PTR, AREA_ID, M."""
    def __init__(s, G): super().__init__('__main__'); s._G = G
    def __getattr__(s, k):
        try: return s._G[k]
        except KeyError: raise AttributeError(k)


def run_walk(rel):
    """walk.py ZONE (sans le modifier), puis second parcours avec field() enveloppé pour relever le type de chaque
    scalaire et de chaque mot pointeur rencontré (walk ne garde que les débuts d'instances de structures).

    EN: walk.py ZONE (without modifying it), then a second traversal with field() wrapped to record the type of each
    scalar and each pointer word met (walk only keeps the starts of structure instances)."""
    old = sys.argv; sys.argv = ['walk.py', rel] + (['--pc'] if PC else []) + (['--hd'] if HD else []) + ([DATA] if DATA else []) + ([VARIANTE] if VARIANTE else [])
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out): ns = runpy.run_path(WALK, run_name='__main__')
    finally: sys.argv = old
    G = ns['field'].__globals__
    parse = G['parse']; area = G['area']; orig = G['field']; n = len(area)
    SC = {}        # décalage → taille de l'élément scalaire (0 : octet d'un champ inconnu) | EN: offset → size of the scalar element (0: byte of an unknown field)
    SCconf = collections.Counter()
    PW = {}        # décalage d'un mot pointeur → (type, contexte) | EN: offset of a pointer word → (type, context)
    UN = {}        # instance d'union → type | EN: union instance → type

    def wfield(off, t, ctx, fields=None, base=None):
        p = parse(t)
        if 0 <= off < n:
            if p[0] == 'sc':
                s = p[1]
                if s == 1 and UNKNOWN_NAMES.match(ctx.split('.')[-1]): s = 0
                if SC.get(off, s) != s: SCconf[(SC[off], s)] += 1
                SC[off] = s
            elif p[0] == 'arr' and parse(p[1])[0] == 'sc':
                # éléments d'un tableau scalaire (vague 20, intégration) : sinon retournés par mots de 4 comme des
                # octets inconnus (chaînes, tableaux de 16 bits du vrac)
                # EN: elements of a scalar array (wave 20, integration): otherwise swapped by words of 4 like unknown
                # bytes
                # (strings, 16-bit arrays of the bulk data)
                s = parse(p[1])[1]
                if s == 1 and UNKNOWN_NAMES.match(ctx.split('.')[-1]): s = 0
                for i in range(p[2] if s else 0):
                    o = off + i * s
                    if o >= n: break
                    if SC.get(o, s) != s: SCconf[(SC[o], s)] += 1
                    SC[o] = s
            elif p[0] in ('ptr', 'fn'):
                PW.setdefault(off, (t, ctx))
                # chaîne désignée par un char * (vague 20, intégration) : octets typés jusqu'au NUL compris, sinon
                # retournés par mots de 4 comme des octets inconnus (textes, noms de niveaux des scripts)
                # EN: string designated by a char * (wave 20, integration): bytes typed up to and including the NUL,
                # otherwise
                # swapped by words of 4 like unknown bytes (texts, level names of the scripts)
                if p[0] == 'ptr' and p[1] == 'char' and G['PTR'].get(off) == G['AREA_ID']:
                    v = G['w'](off)
                    for i in range(4096):
                        if v + i >= n: break
                        SC.setdefault(v + i, 1)
                        if area[v + i] == 0: break
            elif p[0] == 'rec' and p[1].startswith('union '): UN.setdefault(off, p[1])
        return orig(off, t, ctx, fields, base)
    G['field'] = wfield
    G['inst'].clear(); G['stack'].clear(); G['rejects'].clear()
    oldmain = sys.modules.get('__main__'); sys.modules['__main__'] = _Main(G)
    try: G['run'](G['roots'])
    finally: sys.modules['__main__'] = oldmain; G['field'] = orig
    # tableaux scalaires lus au curseur (walk._arr ne pose pas de racine pour un type scalaire) : tables des
    # banques d'animations (même boucle que walk.py) et décalages d'événements sonores du fixe (compte juste avant)
    # EN: scalar arrays read at the cursor (walk._arr puts no root for a scalar type): animation bank tables (same
    # loop as walk.py) and sound event offsets of the fix (count just before)
    w = G['w']; PTR = G['PTR']; AID = G['AREA_ID']; size = G['size']; bi = G['bi']
    extra = collections.Counter()
    def addarr(v, et, cnt, why):
        es = size(et)
        if v + es * cnt > n or cnt > 1 << 22: return
        for i in range(cnt): SC.setdefault(v + i * es, es)
        extra[why] += cnt
    bankwords = set()
    for ab, first, cnt in G['banks']:
        if ab in PTR:
            v = w(ab); o = v + bi(0x5c8) * 13 * cnt
            for i in range(13 * cnt):
                if w(v + 20 * i + 8) != 0:
                    et = G['A3D_SLOT_TYPES'][i % 13]; bankwords.add(o)
                    if et != 'void' and parse(et)[0] == 'sc' and o in PTR and PTR[o] == AID:
                        addarr(w(o), et, w(v + 20 * i + 4), 'banques (' + et + ')')
                    o += 4
    for o, c in G['claim'].items():
        if c[1] == 'racine' and c[2].endswith('[]') and o not in bankwords and parse(c[2][:-2])[0] == 'sc' \
                and PTR.get(o) == AID and o >= 4:
            addarr(w(o), c[2][:-2], w(o - 4), 'racine ' + c[2])
    return dict(G=G, rel=rel, area=area, PTR=PTR, id=AID, SC=SC, SCconf=SCconf, PW=PW, UN=UN, extra=extra,
                dirend=G['dirend'], walkout=out.getvalue())


# ---- types : 32 bits (walk) et natif -----------------------------------------------------------------------------
# EN: ---- types: 32-bit (walk) and native
# -------------------------------------------------------------------------------
class Types:
    def __init__(s, G):
        s._parse = G['parse']; s.L = G['L']; s._sn = {}; s._s32 = {}; s._need = {}; s._pc = {}; s._alias = None; s.mismatch = set()
    def parse(s, t):
        """parse() de walk, nom d'enregistrement normalisé : les types de champs disent « (anonymous at …) », les
        dispositions « (unnamed at …) » (walk ne visite donc pas ces unions anonymes).

        EN: parse() of walk, normalized record name: field types say "(anonymous at …)", layouts "(unnamed at …)" (walk
        therefore does not visit these anonymous unions)."""
        r = s._pc.get(t)
        if r is None:
            r = s._parse(t)
            if r[0] == 'rec' and r[1] not in s.L: r = ('rec', r[1].replace('(anonymous at', '(unnamed at'))
            s._pc[t] = r
        return r
    def size32(s, t):
        if t in s._s32: return s._s32[t]
        p = s.parse(t)
        r = (s.size32(p[1]) * p[2] if p[0] == 'arr' else 4 if p[0] in ('ptr', 'fn') else
             s.L[p[1]][0] if p[0] == 'rec' and p[1] in s.L else p[1] if p[0] == 'sc' else 0)
        s._s32[t] = r; return r
    def nk(s, k):
        """Clé native d'un enregistrement nommé par la disposition 32 bits : les unions et structures anonymes sont
        nommées par leur ligne dans l'en-tête, qui peut avoir bougé entre layouts.json et le natif (en-têtes
        modifiés depuis) ; elles sont appariées par position dans l'enregistrement parent.

        EN: Native key of a record named by the 32-bit layout: anonymous unions and structures are named by their line
        in
        the header, which may have moved between layouts.json and the native one (headers modified since); they are
        matched by position in the parent record."""
        if s._alias is None:
            s._alias = {}; norm = lambda t: t.replace('(anonymous at', '(unnamed at')
            for _ in range(4):
                for k0, (sz, fl) in s.L.items():
                    b = N.get(s._alias.get(k0, k0))
                    if not b or len(b[1]) != len(fl): continue
                    for x, y in zip(fl, b[1]):
                        if x[2] != y[2]: break
                        tx, ty = norm(x[1]), norm(y[1])
                        if tx != ty and 'unnamed at' in tx:
                            s._alias[re.sub(r'(\[\d+\])+$', '', tx)] = re.sub(r'(\[\d+\])+$', '', ty)
            s.alias_collisions = sum(1 for k, v in s._alias.items() if k in N and k != v)
        return s._alias.get(k, k)
    def sc_name(s, t): return t.replace('const ', '').replace('volatile ', '').strip()
    def sizeN(s, t):
        if t in s._sn: return s._sn[t]
        p = s.parse(t)
        r = (s.sizeN(p[1]) * p[2] if p[0] == 'arr' else P if p[0] in ('ptr', 'fn') else
             N[s.nk(p[1])][0] if p[0] == 'rec' and s.nk(p[1]) in N else 0 if p[0] == 'rec' else
             SCN.get(s.sc_name(t), p[1]) if p[0] == 'sc' else 0)
        s._sn[t] = r; return r
    def alignN(s, t):
        p = s.parse(t)
        if p[0] == 'arr': return s.alignN(p[1])
        if p[0] in ('ptr', 'fn'): return P
        if p[0] == 'rec': return N[s.nk(p[1])][2] if s.nk(p[1]) in N else 1
        return max(1, s.sizeN(t))
    def need(s, rec):
        """À recopier : disposition native différente de la disposition 32 bits (taille ou décalages) ; sur une
        cible 32 bits, aussi toute structure qui contient un pointeur. Sans cela, une telle structure restait dans le
        tampon de la zone avec les mots pointeurs du fichier (le jeu la lit en place : textes, listes des familles
        sur la Vita) ; recopiée, ses pointeurs sont traduits comme en 64 bits, chemin validé par le jeu.

        EN: To copy: native layout different from the 32-bit layout (size or offsets); on a 32-bit target, also any
        structure that contains a pointer. Without this, such a structure stayed in the area buffer with the pointer
        words of the file (the game reads it in place: texts, family lists on the Vita); copied, its pointers are
        translated as in 64 bits, a path validated by the game."""
        if rec not in s._need:
            r2 = s.parse(rec)[1]; a = s.L.get(r2); b = N.get(s.nk(r2))
            s._need[rec] = bool(a and b) and (a[0] != b[0] or [f[0] for f in a[1]] != [f[0] for f in b[1]]
                                               or (P == 4 and s.has_ptr(rec)))
        return s._need[rec]
    def has_ptr(s, t, seen=None):
        """Le type t contient-il un pointeur (champ, tableau, structure incluse) ?
        EN: Does type t contain a pointer (field, array, included structure)?"""
        seen = set() if seen is None else seen
        p = s.parse(t)
        if p[0] in ('ptr', 'fn'): return True
        if p[0] == 'arr': return s.has_ptr(p[1], seen)
        if p[0] == 'rec':
            r2 = p[1]
            if r2 in seen or r2 not in s.L: return False
            seen.add(r2)
            return any(s.has_ptr(f[1], seen) for f in s.L[r2][1])
        return False
    def fields(s, rec):
        """Champs appariés (décalage 32, type 32, décalage natif, type natif, nom).
        EN: Matched fields (offset 32, type 32, native offset, native type, name)."""
        a = s.L[rec][1]; b = N[s.nk(rec)][1]
        if [x[2] for x in a] != [y[2] for y in b]: s.mismatch.add(rec)
        return [(x[0], x[1], y[0], y[1], x[2]) for x, y in zip(a, b)]


def T_isptr(T, t): return T.parse(t)[0] in ('ptr', 'fn')


SANS_DSG = '--sans-dsg' in sys.argv     # sans réagencement des tampons de variables de conception (comparaison) | EN: without rearrangement of the design variable buffers (comparison)


def DSG_SIZEN(tid, nel, T):
    """fn_ulSizeOfDsgVar en natif (src/ai_interp/dsgvar.c) : pointeurs, tdstList et mots de tableaux sur 8 octets.
    EN: fn_ulSizeOfDsgVar in native (src/ai_interp/dsgvar.c): pointers, tdstList and array words on 8 bytes."""
    if tid in (0, 1, 2): return 1
    if tid in (3, 4): return 2
    if tid == 8: return 12
    if tid == 9: return T.sizeN('struct tdstList')
    if tid in (5, 6, 7, 12, 21): return 4
    if tid in (10, 11, 13, 14, 15, 16, 17, 18, 19, 20, 22, 23): return P
    if tid == 26: return nel * 3 * P + 8
    if 24 <= tid <= 34: return nel * P + 8
    return 0


# ---- traduction d'une zone ---------------------------------------------------------------------------------------
# EN: ---- translation of an area --------------------------------------------------------------------------------------
class Zone:
    def __init__(s, rel, zones):
        t0 = time.time()
        d = run_walk(rel)
        s.__dict__.update(d); s.zones = zones; zones[s.id] = s
        s.E = s.G['E']; s.bo = s.G['BO']; s.swap = s.bo == 'big'   # ordre du fichier ; natif petit-boutiste | EN: file order; native little-endian
        s.T = Types(s.G); s.n = len(s.area); s.base = ZBASE(s.id)
        s.arena_base = s.base + ((s.n + 15) & ~15)
        s.cnt = collections.Counter(); s.ex = collections.defaultdict(list)
        s.twalk = time.time() - t0
        s.build_units()

    def note(s, k, ex=None, n=1):
        s.cnt[k] += n
        if ex is not None and len(s.ex[k]) < 6: s.ex[k].append(ex)

    def w(s, o): return struct.unpack_from(s.E + 'I', s.area, o)[0]

    # -- unités recopiées --
    # EN: -- copied units --
    def build_units(s):
        T = s.T; cand = []
        s.dsg_prepare()
        for k, (buf, L) in enumerate(s.dsgunits):        # tampons de variables de conception (réagencés) | EN: design variable buffers (rearranged)
            cand.append((buf, buf + L['size32'], ('dsg', k)))
        for off, ts in s.G['inst'].items():
            for t in sorted(ts):          # ordre des noms : départage déterministe (le C fait de même) | EN: name order: deterministic tie-break (the C does the same)
                if T.need(t): cand.append((off, off + s.size32_inst(t, off), t))
        for off, t in s.UN.items():
            if T.need(t): cand.append((off, off + T.size32(t), t))
        s.dirptr = []
        for off, (t, ctx) in s.PW.items():
            if off < s.dirend and ctx == 'racine': continue      # pointeur du répertoire : lu au curseur | EN: directory pointer: read at the cursor
            cand.append((off, off + 4, t))
        cand.sort(key=lambda c: (c[0], -(c[1] - c[0])))
        units = []; nested = collections.Counter(); s.partial = []; s.nestx = collections.Counter()
        for c in cand:
            if units and c[0] < units[-1][1]:
                u = units[-1]
                if c[1] <= u[1]:
                    if c[0] == u[0] and c[2] == u[2]: continue
                    if isinstance(u[2], tuple): nested['imbriquées dans un tampon de variables de conception'] += 1; continue
                    path = []; s.mapN(u[2], c[0] - u[0], want=True, path=path)
                    tc = T.parse(c[2]); key = tc[1] if tc[0] == 'rec' else c[2]
                    if key in path or (tc[0] in ('ptr', 'fn') and path and T.parse(path[-1])[0] in ('ptr', 'fn')):
                        nested['imbriquées (type du champ)'] += 1
                    elif any(x.startswith('union ') for x in path):
                        nested['imbriquées dans une union (membre choisi à la traduction)'] += 1
                    else:
                        nested['imbriquées (autre type que le champ)'] += 1
                        s.nestx[(u[2], c[2], path[-1] if path else None)] += 1
                        s.note('imbriquée hors type de champ', (hex(c[0]), c[2], 'dans', u[2], hex(u[0]), path[-1:]))
                    continue
                # recouvrement partiel : l'unité précédente est tronquée au début de la suivante (DNM_stDynamics,
                # de taille variable selon ulEndFlags) ; ses champs au-delà restent à zéro dans la copie native
                # EN: partial overlap: the previous unit is truncated at the start of the next (DNM_stDynamics, of
                # variable size
                # according to ulEndFlags); its fields beyond stay zero in the native copy
                s.partial.append((c, u)); s.note('unité tronquée (recouvrement partiel)', (u[2], hex(u[0]), c[2], hex(c[0])))
                units[-1] = (u[0], c[0], u[2])
            units.append(c)
        s.units = units; s.nested = nested
        s.ustart = [u[0] for u in units]
        # arène : ordre du fichier, alignements natifs
        # EN: arena: file order, native alignments
        cur = 0; s.unat = []
        for st, en, t in units:
            a = 8 if isinstance(t, tuple) else T.alignN(t)
            cur = (cur + a - 1) & ~(a - 1); s.unat.append(cur)
            cur += s.dsgunits[t[1]][1]['sizeN'] if isinstance(t, tuple) else T.sizeN(t)
        s.arena_size = cur
        s.inunit = bytearray(s.n)
        for st, en, t in units: s.inunit[st:min(en, s.n)] = b'\1' * (min(en, s.n) - st)

    # -- tampons de variables de conception : disposition native (chargeur C : r3_loader.c, même logique) --
    # Chaque variable d'un tampon (tdstDsgVar.p_cDsgMemDefaultInit, tdstDsgMem.p_cDsgMemBuffer(Init)) prend sa
    # taille native (fn_ulSizeOfDsgVar en natif, src/ai_interp/dsgvar.c : pointeurs, tdstList et mots des tableaux
    # AI_tdxDsgVarWord sur 8 octets) à un décalage aligné sur 8, dans l'ordre des décalages 32 bits ; le nombre
    # d'éléments d'un tableau est l'écart au décalage suivant (ou à ulSize). Le tampon devient une unité recopiée ;
    # après la recopie, tdstDsgVarInfo.ulOffsetInDsgMem et tdstDsgVar.ulSize des descriptions de la zone reçoivent
    # les valeurs natives (dsg_fix_descs).
    # EN: -- design variable buffers: native layout (C loader: r3_loader.c, same logic) --
    # Each variable of a buffer (tdstDsgVar.p_cDsgMemDefaultInit, tdstDsgMem.p_cDsgMemBuffer(Init)) takes its
    # native size (fn_ulSizeOfDsgVar in native, src/ai_interp/dsgvar.c: pointers, tdstList and words of
    # AI_tdxDsgVarWord arrays on 8 bytes) at an offset aligned on 8, in the order of the 32-bit offsets; the number
    # of elements of an array is the gap to the next offset (or to ulSize). The buffer becomes a copied unit; after
    # the copy, tdstDsgVarInfo.ulOffsetInDsgMem and tdstDsgVar.ulSize of the area's descriptions receive the native
    # values (dsg_fix_descs).
    def _dsg_ptr(s):
        return s.G['OVR']['tdstDsgVar.p_cDsgMemDefaultInit'].__globals__['DSG_PTR']

    def _zone_de(s, o):
        z = s.PTR.get(o)
        if z is None: return None
        if z == s.id: return (s.area, s.bo, s.id)
        if z == 0 and 0 in s.zones: return (s.zones[0].area, s.zones[0].bo, 0)
        return None

    @staticmethod
    def _rd(v, o, n=4): return int.from_bytes(v[0][o:o + n], v[1])

    def dsg_layout(s, owner, v, desc):
        key = (v[2], desc)
        if key in owner.dsgL: return owner.dsgL[key]
        info = s._rd(v, desc + 4); nv = v[0][desc + 12] if desc + 12 < len(v[0]) else 0
        size32 = s._rd(v, desc + 8); vars_ = []
        for i in range(nv):
            if info + 16 * i + 8 > len(v[0]): break
            vars_.append([s._rd(v, info + 16 * i), s._rd(v, info + 16 * i + 4)])
        vars_.sort(key=lambda x: x[0])
        cur = 0; out = []
        for i, (o32, tid) in enumerate(vars_):
            nxt = vars_[i + 1][0] if i + 1 < len(vars_) else size32
            sz = nxt - o32 if nxt > o32 else 0
            nel = ((sz - 8) // 12 if sz >= 8 else 0) if tid == 26 else ((sz - 8) // 4 if sz >= 8 else 0) if 24 <= tid <= 34 else 0
            cur = (cur + 7) & ~7
            szN = DSG_SIZEN(tid, nel, s.T)
            out.append(dict(off32=o32, size32=sz, offN=cur, sizeN=szN, tid=tid, nel=nel)); cur += szN
        L = dict(zone=v[2], desc=desc, size32=size32, sizeN=(cur + 7) & ~7, vars=out)
        owner.dsgL[key] = L
        return L

    def dsg_add(s, buf, v, desc):
        owner = s if v[2] == s.id else s.zones.get(v[2])
        if owner is None or buf in s.dsgbufset: return
        L = s.dsg_layout(owner, v, desc)
        if L['size32'] == 0: return
        s.dsgbufset.add(buf); s.dsgunits.append((buf, L))

    def dsg_prepare(s):
        s.dsgunits = []; s.dsgbufset = set(); s.dsgL = getattr(s, 'dsgL', {})
        if SANS_DSG: return
        ins = sorted((o, t) for o, ts in s.G['inst'].items() for t in ts if t in ('struct tdstDsgVar', 'struct tdstDsgMem'))
        cur = (s.area, s.bo, s.id)
        for o, t in ins:
            if t == 'struct tdstDsgVar':
                s.dsg_layout(s, cur, o)
                if s.PTR.get(o) == s.id: s.dsg_add(s.w(o), cur, o)
            else:
                z1 = s._zone_de(o)
                if z1 is None: continue
                pp = s.w(o)
                if z1[0] is s.area:
                    z2 = s._zone_de(pp)
                    if z2 is None: continue
                else: z2 = z1
                desc = s._rd(z1, pp)
                for fo in (4, 8):
                    if s.PTR.get(o + fo) == s.id: s.dsg_add(s.w(o + fo), z2, desc)

    @staticmethod
    def dsg_word_offN(tid, k):
        """Décalage natif du mot k des éléments d'un tableau (après l'en-tête) : 8 octets par mot ; pour un tableau de
        vecteurs (26), les 3 réels d'un élément restent contigus au début de ses 3 mots (fn_p_vDsgVarArrayElement,
        fn_ucGetDsgVarVector).

        EN: Native offset of word k of the elements of an array (after the header): 8 bytes per word; for an array of
        vectors (26), the 3 floats of an element stay contiguous at the start of its 3 words
        (fn_p_vDsgVarArrayElement, fn_ucGetDsgVarVector)."""
        return (k // 3) * 3 * P + (k % 3) * 4 if tid == 26 else k * P

    def dsg_mapN(s, L, r):
        """→ (décalage natif, mot pointeur natif ?) | EN: → (native offset, native pointer word?)"""
        D = s._dsg_ptr()
        for v in L['vars']:
            if r < v['off32'] or r >= v['off32'] + max(1, v['size32']): continue
            q = r - v['off32']; isp = v['tid'] in D and q == 0
            if v['tid'] == 9: return v['offN'] + s.mapN('struct tdstList', q)[0], isp
            if 24 <= v['tid'] <= 34 and q >= 8:
                if q % 4 == 0 and v['tid'] != 26: isp = True
                return v['offN'] + 8 + s.dsg_word_offN(v['tid'], (q - 8) // 4) + (q - 8) % 4, isp
            return v['offN'] + q, isp
        return r, False

    def dsg_mapI(s, L, rN):
        for v in L['vars']:
            if not (v['offN'] <= rN < v['offN'] + max(1, v['sizeN'])): continue
            q = rN - v['offN']
            if v['tid'] == 9: return v['off32'] + s.mapI('struct tdstList', q)
            if v['tid'] == 26 and q >= 8:
                e, r = divmod(q - 8, 3 * P)
                return v['off32'] + 8 + e * 12 + min(r, 11)
            if 24 <= v['tid'] <= 34 and q >= 8: return v['off32'] + 8 + (q - 8) // P * 4 + min((q - 8) % P, 3)
            return v['off32'] + q
        return rN

    def tr_dsg(s, L, st, no):
        D = s._dsg_ptr(); A = s.arena; lim = s.lim; s.lim = s.n
        for v in L['vars']:
            f = st + v['off32']; o = no + v['offN']; tid = v['tid']
            if f >= s.n or v['sizeN'] == 0: continue
            if tid in (0, 1, 2): A[o] = s.area[f]
            elif tid in (3, 4): A[o:o + 2] = s._rd((s.area, s.bo), f, 2).to_bytes(2, 'little')
            elif tid in (5, 6, 7, 12, 21): A[o:o + 4] = s._rd((s.area, s.bo), f).to_bytes(4, 'little')
            elif tid == 8:
                for k in range(3): A[o + 4 * k:o + 4 * k + 4] = s._rd((s.area, s.bo), f + 4 * k).to_bytes(4, 'little')
            elif tid == 9: s.tr('struct tdstList', 'struct tdstList', f, A, o, 'tdstList (variable de conception)')
            elif tid in D: struct.pack_into(PF, A, o, s.ptrval(f, 'variable de conception')); s.note('pointeurs traduits')
            elif 24 <= tid <= 34:
                et = s._rd((s.area, s.bo), f); A[o:o + 4] = et.to_bytes(4, 'little'); A[o + 4:o + 8] = s.area[f + 4:f + 8]
                for k in range(3 * v['nel'] if tid == 26 else v['nel']):
                    fe = f + 8 + 4 * k; oe = o + 8 + s.dsg_word_offN(tid, k)
                    if fe + 4 > s.n: break
                    if tid != 26 and et in D:
                        struct.pack_into(PF, A, oe, s.ptrval(fe, 'élément de tableau (variable de conception)')); s.note('pointeurs traduits')
                    else: A[oe:oe + 4] = s._rd((s.area, s.bo), fe).to_bytes(4, 'little')
        s.lim = lim

    def chk_dsg(s, L, st, no, chk, out, checked, bad):
        """Vérification d'un tampon réagencé : relecture et retraduction vers le fichier (comme chk).
        EN: Check of a rearranged buffer: rereading and retranslation to the file (like chk)."""
        D = s._dsg_ptr(); A = s.arena
        def ptr(fo, oN):
            a = struct.unpack_from(PF, A, oN)[0]; v = s.w(fo); checked['pointeurs'] += 1
            if fo in s.PTR:
                Zt = s.zones.get(s.PTR[fo])
                if Zt is None: return
                back = s.inv_addr(a)
                if a != Zt.addr(v, count=False) or back != (s.PTR[fo], v): bad['pointeur (variable de conception)'] += 1
                else: struct.pack_into(s.E + 'I', out, fo, back[1])
            else: struct.pack_into(s.E + 'I', out, fo, a & 0xffffffff)
        def sc(fo, oN, n):
            out[fo:fo + n] = int.from_bytes(A[oN:oN + n], 'little').to_bytes(n, s.bo); checked['scalaires'] += 1
        for v in L['vars']:
            f = st + v['off32']; o = no + v['offN']; tid = v['tid']
            if f >= s.n or v['sizeN'] == 0: continue
            if tid in (0, 1, 2): out[f] = A[o]
            elif tid in (3, 4): sc(f, o, 2)
            elif tid in (5, 6, 7, 12, 21): sc(f, o, 4)
            elif tid == 8:
                for k in range(3): sc(f + 4 * k, o + 4 * k, 4)
            elif tid == 9: chk('struct tdstList', 'struct tdstList', f, o, 'tdstList')
            elif tid in D: ptr(f, o)
            elif 24 <= tid <= 34:
                et = int.from_bytes(A[o:o + 4], 'little'); sc(f, o, 4); out[f + 4:f + 8] = A[o + 4:o + 8]
                for k in range(3 * v['nel'] if tid == 26 else v['nel']):
                    fe = f + 8 + 4 * k; oe = o + 8 + s.dsg_word_offN(tid, k)
                    if fe + 4 > s.n: break
                    if tid != 26 and et in D: ptr(fe, oe)
                    else: sc(fe, oe, 4)

    def _loc(s, a):
        if s.base <= a < s.base + s.n: return s.native, a - s.base
        if s.arena_base <= a < s.arena_base + s.arena_size: return s.arena, a - s.arena_base
        return None

    def dsg_fix_descs(s):
        for (zid, desc), L in list(s.dsgL.items()):
            if zid != s.id: continue
            p = s._loc(s.addr(desc + 8, count=False))
            if p: p[0][p[1]:p[1] + 4] = L['sizeN'].to_bytes(4, 'little')
            p = s._loc(s.addr(desc + 4, count=False))
            if not p: continue
            infoN = s._loc(struct.unpack_from(PF, p[0], p[1])[0])
            if not infoN: continue
            b, io = infoN
            for j in range(len(L['vars'])):
                o32 = struct.unpack_from('<I', b, io + 16 * j)[0]
                for v in L['vars']:
                    if v['off32'] == o32: struct.pack_into('<I', b, io + 16 * j, v['offN']); break

    def slot_size(s, off):
        """Taille du champ natif à off (8 : pointeur, union, variable pointeur ; 4 sinon) : même règle que le C.
        EN: Size of the native field at off (8: pointer, union, pointer variable; 4 otherwise): same rule as the C."""
        i = s.unit_of(off)
        if i is None: return 4
        st, en, t = s.units[i]
        if isinstance(t, tuple): return P if s.dsg_mapN(s.dsgunits[t[1]][1], off - st)[1] else 4
        path = []; rN, ok, ft = s.mapN(t, off - st, want=True, path=path)
        return P if (ft is not None and T_isptr(s.T, ft)) or any(x.startswith('union ') for x in path) else 4

    def size32_inst(s, t, off):
        """Taille d'une instance dans le fichier : DNM_stDynamics n'a que les blocs annoncés par ulEndFlags
        (DNM_fn_ulDynamicsSize, src/dnm/dnm.c ; même règle que schema/ia.py) ; la copie native garde la taille
        native complète (champs absents à zéro).

        EN: Size of an instance in the file: DNM_stDynamics only has the blocks announced by ulEndFlags
        (DNM_fn_ulDynamicsSize, src/dnm/dnm.c; same rule as schema/ia.py); the native copy keeps the full native
        size (absent fields zero)."""
        if t == 'struct DNM_stDynamics':
            fo = next(f[0] for f in s.T.L[t][1] if f[2] == 'ulEndFlags')
            fl = s.w(off + fo) if off + fo + 4 <= s.n else 0
            return 0x328 if fl & 4 else 0x1d4 if fl & 2 else 0x14c
        return s.T.size32(t)

    def unit_of(s, off):
        i = bisect.bisect_right(s.ustart, off) - 1
        if i >= 0 and off < s.units[i][1]: return i
        return None

    # -- correspondance d'un décalage intérieur (32 → natif) --
    # EN: -- mapping of an inner offset (32 → native) --
    def mapN(s, t, r, want=False, path=None):
        """→ (décalage natif, début de champ ?, type du champ visé si want). path (liste) reçoit les types
        (normalisés) qui commencent exactement à r, du plus extérieur au plus intérieur.

        EN: → (native offset, start of a field?, type of the targeted field if want). path (list) receives the
        (normalized) types that start exactly at r, from the outermost to the innermost."""
        T = s.T; p = T.parse(t)
        if path is not None and (r == 0 or p[0] == 'rec' and p[1].startswith('union ')):
            path.append(p[1] if p[0] == 'rec' else t)
        if p[0] == 'arr':
            es = T.size32(p[1])
            if es == 0: return r, False, None
            i, rr = divmod(r, es)
            sub, ok, ft = s.mapN(p[1], rr, want, path)
            return i * T.sizeN(p[1]) + sub, ok, ft
        if p[0] == 'rec' and T.nk(p[1]) in N and p[1] in T.L:
            if r == 0 and not want: return 0, True, t
            fl = T.fields(p[1])
            if p[1].startswith('union '):
                f = s.union_pref(p[1])
                if f is None or T.size32(f[1]) <= r:
                    cands = [f for f in fl if T.size32(f[1]) > r] or fl
                    f = cands[0]
                sub, ok, ft = s.mapN(f[1], r, want, path); return f[2] + sub, ok, ft
            best = None
            for f in fl:
                if f[1] == 'bitfield': continue
                if f[0] <= r < f[0] + max(1, T.size32(f[1])): best = f
            if best is None: return r, False, None
            sub, ok, ft = s.mapN(best[1], r - best[0], want, path)
            return best[2] + sub, ok, ft
        return r, r == 0, t

    def mapI(s, t, rN):
        """Inverse : décalage natif → décalage 32 bits. | EN: Inverse: native offset → 32-bit offset."""
        T = s.T; p = T.parse(t)
        if p[0] == 'arr':
            es = T.sizeN(p[1])
            if es == 0: return rN
            i, rr = divmod(rN, es); return i * T.size32(p[1]) + s.mapI(p[1], rr)
        if p[0] == 'rec' and T.nk(p[1]) in N and p[1] in T.L:
            if rN == 0: return 0
            fl = T.fields(p[1])
            if p[1].startswith('union '):
                cands = [f for f in fl if T.size32(f[1]) > 0] or fl
                f = cands[0]
                for g in fl:
                    if T.sizeN(g[3]) > rN: f = g; break
                pf = s.union_pref(p[1])
                if pf is not None and T.sizeN(pf[3]) > rN: f = pf
                return f[0] + s.mapI(f[1], rN - f[2])
            best = None
            for f in fl:
                if f[1] == 'bitfield': continue
                if f[2] <= rN < f[2] + max(1, T.sizeN(f[3])): best = f
            if best is None: return rN
            return best[0] + s.mapI(best[1], rN - best[2])
        return rN

    def addr(s, off, count=True):
        """Adresse native de la traduction du décalage off de cette zone.
        EN: Native address of the translation of offset off of this area."""
        i = s.unit_of(off)
        if i is None: return s.base + off
        st, en, t = s.units[i]
        if off == st: return s.arena_base + s.unat[i]
        if isinstance(t, tuple): return s.arena_base + s.unat[i] + s.dsg_mapN(s.dsgunits[t[1]][1], off - st)[0]
        rN, ok, _ = s.mapN(t, off - st)
        if count:
            s.note('cibles intérieures')
            if not ok: s.note('cibles intérieures hors début de champ', (hex(off), t, hex(st)))
        return s.arena_base + s.unat[i] + rN

    def inv_addr(s, a):
        """Adresse native → (zone, décalage du fichier). | EN: Native address → (area, file offset)."""
        z = (a >> 36) - 1; Z = s.zones.get(z)
        if Z is None: return None
        if a < Z.arena_base: return z, a - Z.base
        r = a - Z.arena_base
        i = bisect.bisect_right(Z.unat, r) - 1
        st, en, t = Z.units[i]
        if isinstance(t, tuple): return z, st + Z.dsg_mapI(Z.dsgunits[t[1]][1], r - Z.unat[i])
        return z, st + Z.mapI(t, r - Z.unat[i])

    # -- valeur d'un pointeur --
    # EN: -- value of a pointer --
    def ptrval(s, fo, ctx):
        v = s.w(fo)
        if fo in s.PTR:
            Zt = s.zones.get(s.PTR[fo])
            if Zt is None: s.note('cible dans une zone non traduite', (hex(fo), s.PTR[fo])); return 0
            return Zt.addr(v)
        if v == 0: return 0
        if v == 0xcdcdcdcd: s.note('0xcdcdcdcd → NULL', ctx); return 0
        s.note('pointeur non relogé non nul (copié, étendu par zéros)', (ctx, hex(v))); return v

    # -- recopie d'une valeur 32 bits (ordre du fichier) en natif petit-boutiste --
    # EN: -- copy of a 32-bit value (file order) to native little-endian --
    def tr(s, t32, tN, fo, buf, no, ctx):
        T = s.T; p = T.parse(t32)
        if p[0] == 'arr':
            e32 = p[1]; eN = T.parse(tN)[1] if T.parse(tN)[0] == 'arr' else tN
            s32 = T.size32(e32); sN = T.sizeN(eN)
            for i in range(p[2]): s.tr(e32, eN, fo + i * s32, buf, no + i * sN, ctx)
            return
        if p[0] == 'rec':
            if T.nk(p[1]) not in N or p[1] not in T.L: s.note('structure sans disposition', p[1]); return
            fl = T.fields(p[1])
            if p[1].startswith('union '): return s.tr_union(p[1], fo, buf, no, ctx)
            rn = p[1].split(' ', 1)[-1]
            for o32, ft32, oN, ftN, fn in fl:
                if ft32 == 'bitfield': s.note('champ de bits'); continue
                f = fo + o32
                if f >= s.lim: s.note('champs absents (unité de taille variable ou tronquée) laissés à zéro'); continue
                q = T.parse(ft32)
                if UNKNOWN_NAMES.match(fn) and q[0] == 'arr' and T.size32(q[1]) == 1:
                    s.tr_unknown(f, T.size32(ft32), buf, no + oN, rn + '.' + fn)
                    # GEO_tdstElementIndexedTriangles.aPad1c : octets dans geo.h, mais son premier mot est un pointeur
                    # (d_xListOfFacesEdges, vue GLI_tdstIndexedTrianglesView ; cible typée par l'annotation du schéma) :
                    # pointeur natif sur les 8 octets du champ (le second mot est nul) ; r3_loader.c fait de même
                    # EN: GEO_tdstElementIndexedTriangles.aPad1c: bytes in geo.h, but its first word is a pointer
                    # (d_xListOfFacesEdges, GLI_tdstIndexedTrianglesView view; target typed by the schema annotation):
                    # native pointer on the 8 bytes of the field (the second word is null); r3_loader.c does the same
                    if rn + '.' + fn == 'GEO_tdstElementIndexedTriangles.aPad1c' and T.sizeN(ftN) >= P \
                            and f + 4 <= s.n and (f in s.PTR or s.w(f) == 0):
                        struct.pack_into(PF, buf, no + oN, s.ptrval(f, rn + '.' + fn)); s.note('pointeurs traduits (aPad1c)')
                    continue
                s.tr(ft32, ftN, f, buf, no + oN, rn + '.' + fn)
            return
        if p[0] in ('ptr', 'fn'):
            struct.pack_into(PF, buf, no, s.ptrval(fo, ctx)); s.note('pointeurs traduits'); return
        if p[0] == 'sc':
            s32 = p[1]; sN = T.sizeN(tN); nm = T.sc_name(t32)
            if s32 == 4 and fo in s.PTR: s.note('mot relogé dans un champ scalaire (non traduit)', ctx)
            if fo + s32 > s.n: return
            if s32 == 1: buf[no] = s.area[fo]; return
            v = int.from_bytes(s.area[fo:fo + s32], s.bo)
            if sN > s32:
                if nm in SIGNED and v >> (8 * s32 - 1): v -= 1 << (8 * s32)
                s.note(f'scalaire élargi {s32}→{sN} ({nm})')
                buf[no:no + sN] = (v & ((1 << (8 * sN)) - 1)).to_bytes(sN, 'little')
            else:
                buf[no:no + s32] = v.to_bytes(s32, 'little')

    def tr_unknown(s, f, n, buf, no, ctx):
        """Champ inconnu (aUnknown/aPad, octets) : copié tel quel puis retourné par mot de 4 aligné (fichier
        gros-boutiste seulement).

        EN: Unknown field (aUnknown/aPad, bytes): copied as is then swapped by aligned words of 4 (big-endian file
        only)."""
        raw = bytearray(s.area[f:f + n])
        if not s.swap:
            if any((f + k) in s.PTR for k in range(0, n) if (f + k) % 4 == 0 and k + 4 <= n):
                s.note('mot relogé dans un champ inconnu (non traduit)', ctx)
            s.note('octets inconnus copiés tels quels (fichier petit-boutiste)', n=n); buf[no:no + n] = raw; return
        for k in range(0, n):
            if (f + k) % 4 == 0 and k + 4 <= n:
                raw[k:k + 4] = raw[k:k + 4][::-1]; s.note('octets inconnus retournés par mot (unités)', n=4)
                if (f + k) in s.PTR: s.note('mot relogé dans un champ inconnu (non traduit)', ctx)
        rest = n - 4 * sum(1 for k in range(n) if (f + k) % 4 == 0 and k + 4 <= n)
        if rest: s.note('octets inconnus laissés tels quels (unités)', n=rest)
        buf[no:no + n] = raw

    def union_member(s, rec, fo):
        """Membre retenu pour traduire une union : celui qui a un pointeur à chaque mot relogé, sinon le premier.
        EN: Member retained to translate a union: the one that has a pointer at each relocated word, else the first."""
        T = s.T; fl = T.fields(rec); n = T.L[rec][0]
        reloc = [k for k in range(0, n, 4) if (fo + k) in s.PTR]
        if reloc:
            for f in fl:
                if all(s.mapN(f[1], k, want=True)[2] is not None and T.parse(s.mapN(f[1], k, want=True)[2])[0] in ('ptr', 'fn')
                       for k in reloc if k < T.size32(f[1])) and any(k < T.size32(f[1]) for k in reloc):
                    return f
        pf = s.union_pref(rec)
        return pf if pf is not None else fl[0]

    def union_pref(s, rec):
        """Membre préféré d'une union sans mot relogé : tableau de pointeurs frère du premier membre quand celui-ci
        est un tableau de scalaires de 4 octets de même longueur (identifiants d'événements sonores remplacés par des
        adresses : CINE_tdstCineActor_.a_lBeginSoundEvent / a_hBeginSoundEvent) ; pas natif des pointeurs.

        EN: Preferred member of a union without a relocated word: array of pointers that is a sibling of the first
        member
        when the latter is an array of 4-byte scalars of the same length (sound event identifiers replaced by
        addresses: CINE_tdstCineActor_.a_lBeginSoundEvent / a_hBeginSoundEvent); native step of the pointers."""
        T = s.T; fl = T.fields(rec); a = T.parse(fl[0][1])
        if a[0] != 'arr' or a[2] < 2 or T.parse(a[1])[0] != 'sc' or T.size32(a[1]) != 4: return None
        for f in fl[1:]:
            b = T.parse(f[1])
            if b[0] == 'arr' and b[2] == a[2] and T.parse(b[1])[0] in ('ptr', 'fn'): return f
        return None

    def tr_union(s, rec, fo, buf, no, ctx):
        f = s.union_member(rec, fo)
        s.note('unions traduites (membre ' + f[4] + ')')
        n32 = s.T.L[rec][0]; m32 = s.T.size32(f[1])
        s.tr(f[1], f[3], fo, buf, no + f[2], ctx + '.' + f[4])
        if m32 < n32:   # octets de l'union au-delà du membre retenu : mots retournés | EN: bytes of the union beyond the retained member: words swapped
            s.tr_unknown(fo + m32, n32 - m32, buf, no + f[2] + s.T.sizeN(f[3]), ctx)

    # -- vrac (tampon de la zone) --
    # EN: -- bulk data (area buffer) --
    def build_bulk(s):
        nat = bytearray(s.area); n = s.n; inu = s.inunit
        cov = bytearray(n)              # octets du vrac typés | EN: typed bytes of the bulk data
        swaps = []                      # (décalage, taille) retournés | EN: (offset, size) swapped
        conf = 0
        for off, sz in sorted(s.SC.items()):
            if inu[off]: continue
            if sz == 0: continue        # inconnu : traité avec le reste | EN: unknown: handled with the rest
            if off + sz > n: continue
            if any(cov[off:off + sz]): conf += sz; continue
            cov[off:off + sz] = b'\1' * sz
            if sz > 1: swaps.append((off, sz))
        unk_words = 0; unk_rest = 0
        o = 0
        # octets du vrac sans type : mot de 4 aligné entièrement non typé → retourné
        # EN: untyped bytes of the bulk data: aligned word of 4 entirely untyped → swapped
        for o in range(0, n - 3, 4):
            if not (cov[o] or cov[o + 1] or cov[o + 2] or cov[o + 3] or inu[o] or inu[o + 1] or inu[o + 2] or inu[o + 3]):
                swaps.append((o, 4)); unk_words += 1
                cov[o:o + 4] = b'\2\2\2\2'
        for o in range(n):
            if not cov[o] and not inu[o]: unk_rest += 1
        if not s.swap: swaps = []        # fichier petit-boutiste (PC) : vrac laissé tel quel | EN: little-endian file (PC): bulk data left as is
        for off, sz in swaps: nat[off:off + sz] = nat[off:off + sz][::-1]
        for (st, en, t) in s.units: nat[st:min(en, n)] = bytes(min(en, n) - st)   # recopiés : morts dans le tampon | EN: copied: dead in the buffer
        s.native = nat; s.swaps = swaps
        s.bulk = dict(vrac=n - sum(1 for b in inu if b), types=sum(1 for b in cov if b == 1),
                      inconnus_par_mot=4 * unk_words, inconnus_restants=unk_rest, conflits_de_taille=conf)

    def build_arena(s):
        s.arena = bytearray(s.arena_size)
        for i, (st, en, t) in enumerate(s.units):
            s.lim = min(en, s.n)
            if isinstance(t, tuple): s.tr_dsg(s.dsgunits[t[1]][1], st, s.unat[i]); continue
            s.tr(t, t, st, s.arena, s.unat[i], s.PW[st][1] if st in s.PW and T_isptr(s.T, t) else t)
        # pointeurs du répertoire et mots relogés hors unité
        # EN: directory pointers and relocated words outside units
        s.dirtab = {}; s.orphans = []
        for o in sorted(s.PTR):
            if s.inunit[o]: continue
            c = s.G['claim'].get(o)
            if o < s.dirend or (c and c[1] == 'racine'): s.dirtab[o] = s.ptrval(o, 'répertoire')
            else: s.orphans.append(o)

    # -- cible 32 bits : mots relogés réécrits en place (miroir de la fin de bulk, port/loader/r3_loader.c) --
    # EN: -- 32-bit target: relocated words rewritten in place (mirror of the end of bulk, port/loader/r3_loader.c) --
    def inplace_ptrs(s):
        """Chaque mot relogé (.ptr) hors des unités, ou qui est à lui seul une unité de 4 octets, reçoit dans le
        tampon son adresse native (valeur de l'arène, ou traduction du décalage) : le jeu lit en place les blocs dont
        la disposition 32 bits est la native.

        EN: Each relocated word (.ptr) outside the units, or that is by itself a 4-byte unit, receives its native
        address
        in the buffer (arena value, or translation of the offset): the game reads in place the blocks whose 32-bit
        layout is the native one."""
        s.inplace = 0
        if P != 4: return
        for o in sorted(s.PTR):
            if o & 3 or o + 4 > s.n: continue
            i = s.unit_of(o)
            if i is not None and i >= 0:
                st, en, t = s.units[i]
                if st != o or en != o + 4 or isinstance(t, tuple): continue
                v = s.arena[s.unat[i]:s.unat[i] + 4]
            else:
                v = struct.pack('<I', s.ptrval(o, 'en place') & 0xffffffff)
            s.native[o:o + 4] = v
            s.inplace += 1

    # -- auto-vérification --
    # EN: -- self-check --
    def verify(s):
        """1) relecture champ par champ de chaque unité ; 2) retraduction native → 32 bits dans l'ordre du fichier.
        EN: 1) field-by-field rereading of each unit; 2) retranslation native → 32 bits in file order."""
        T = s.T; bad = collections.Counter(); exb = []
        out = bytearray(s.native)
        for off, sz in s.swaps: out[off:off + sz] = out[off:off + sz][::-1]
        checked = collections.Counter(); lim = [s.n]

        def chk(t32, tN, fo, no, ctx):
            p = T.parse(t32)
            if p[0] == 'arr':
                e32 = p[1]; eN = T.parse(tN)[1]
                for i in range(p[2]): chk(e32, eN, fo + i * T.size32(e32), no + i * T.sizeN(eN), ctx)
                return
            if p[0] == 'rec':
                if T.nk(p[1]) not in N or p[1] not in T.L: return
                if p[1].startswith('union '):
                    f = s.union_member(p[1], fo); n32 = T.L[p[1]][0]; m32 = T.size32(f[1])
                    chk(f[1], f[3], fo, no + f[2], ctx)
                    if m32 < n32: unk(fo + m32, n32 - m32, no + f[2] + T.sizeN(f[3]))
                    return
                for o32, ft32, oN, ftN, fn in T.fields(p[1]):
                    if ft32 == 'bitfield' or fo + o32 >= lim[0]: continue
                    q = T.parse(ft32)
                    if UNKNOWN_NAMES.match(fn) and q[0] == 'arr' and T.size32(q[1]) == 1:
                        unk(fo + o32, T.size32(ft32), no + oN); continue
                    chk(ft32, ftN, fo + o32, no + oN, fn)
                return
            if p[0] in ('ptr', 'fn'):
                a = struct.unpack_from(PF, s.arena, no)[0]; v = s.w(fo); checked['pointeurs'] += 1
                if fo in s.PTR:
                    Zt = s.zones.get(s.PTR[fo])
                    if Zt is None: return
                    if a != Zt.addr(v, count=False): bad['pointeur ≠ adresse de la cible'] += 1; exb.append((hex(fo), ctx))
                    back = s.inv_addr(a)
                    if back != (s.PTR[fo], v): bad['retraduction du pointeur'] += 1; exb.append((hex(fo), ctx, back, v))
                    else: struct.pack_into(s.E + 'I', out, fo, back[1])
                else:
                    if a != (0 if v == 0xcdcdcdcd else v): bad['pointeur non relogé'] += 1
                    struct.pack_into(s.E + 'I', out, fo, a & 0xffffffff)
                return
            if p[0] == 'sc':
                s32 = p[1]; sN = T.sizeN(tN)
                if fo + s32 > s.n: return
                fv = int.from_bytes(s.area[fo:fo + s32], s.bo)
                nv = int.from_bytes(s.arena[no:no + sN], 'little')
                if T.sc_name(t32) in SIGNED and sN > s32 and fv >> (8 * s32 - 1):
                    ok = nv == fv + ((1 << (8 * sN)) - (1 << (8 * s32)))
                else: ok = nv == fv
                checked['scalaires'] += 1
                if not ok: bad['scalaire relu ≠ fichier'] += 1; exb.append((hex(fo), ctx))
                out[fo:fo + s32] = (nv & ((1 << (8 * s32)) - 1)).to_bytes(s32, s.bo)

        def unk(f, n, no):
            raw = bytearray(s.arena[no:no + n])
            for k in range(n if s.swap else 0):
                if (f + k) % 4 == 0 and k + 4 <= n: raw[k:k + 4] = raw[k:k + 4][::-1]
            out[f:f + n] = raw; checked['octets inconnus'] += n

        for i, (st, en, t) in enumerate(s.units):
            lim[0] = min(en, s.n)
            if isinstance(t, tuple): s.chk_dsg(s.dsgunits[t[1]][1], st, s.unat[i], chk, out, checked, bad); continue
            chk(t, t, st, s.unat[i], t)
        for o, a in s.dirtab.items():   # répertoire : retraduit par la table | EN: directory: retranslated through the table
            if o in s.PTR and s.PTR[o] in s.zones:
                back = s.inv_addr(a) if a else None
                if back == (s.PTR[o], s.w(o)): struct.pack_into(s.E + 'I', out, o, back[1])
                else: bad['pointeur du répertoire'] += 1
        diff = [o for o in range(0, s.n - 3, 4) if out[o:o + 4] != s.area[o:o + 4]]
        why = collections.Counter()
        for o in diff:
            v = s.w(o)
            why['0xcdcdcdcd → NULL' if v == 0xcdcdcdcd else 'mot relogé hors unité (orphelin)' if o in s.PTR
                else 'autre'] += 1
        tail = s.n - (s.n & ~3)
        if tail and out[s.n & ~3:] != s.area[s.n & ~3:]: why['fin non alignée'] += 1
        s.verif = dict(controles=dict(checked), erreurs=dict(bad), exemples=exb[:10],
                       aller_retour=dict(mots_differents=len(diff), detail=dict(why),
                                         exemples=[hex(o) for o in diff if s.w(o) != 0xcdcdcdcd][:10]))

    # -- décalages d'événements sonores (identifiants u32, remplacés après chargement des banques) --
    # EN: -- sound event offsets (u32 identifiers, replaced after loading the banks) --
    def sound_events(s):
        """PLD_g_d_ulFixSoundEventOffsets (fixe) ; PLD_tdstLevelMisc.d_ulSoundEventOffsets (niveau : les
        ulNbTransitionSoundEvents premiers visent la zone de transition). Chaque décalage du fichier est traduit en
        adresse native du champ (identifiant gardé tel quel) ; taille du champ natif : 8 (pointeur, union, variable
        de conception pointeur) ou 4 (vrac ou champ de 4 octets : pas de place pour une adresse 64 bits).

        EN: PLD_g_d_ulFixSoundEventOffsets (fix); PLD_tdstLevelMisc.d_ulSoundEventOffsets (level: the first
        ulNbTransitionSoundEvents point into the transition area). Each offset of the file is translated into the
        native address of the field (identifier kept as is); size of the native field: 8 (pointer, union, pointer
        design variable) or 4 (bulk data or 4-byte field: no room for a 64-bit address)."""
        G = s.G; w = s.w; out = []
        if s.id == 0:
            c = [o for o, v in G['claim'].items() if v == ('typé', 'racine', 'unsigned int[]')]
            if c: out = [(s, w(w(c[0]) + 4 * i)) for i in range(w(c[0] - 4))]
        elif s.id == 1 and 'PLD_tdstLevelMisc' in G['ROOTS']:
            m = G['ROOTS']['PLD_tdstLevelMisc']; nl = w(m + 0x28); nt = w(m + 0x2c); d = w(m + 0x30)
            tz = s.zones.get(2)
            for i in range(nl + nt):
                out.append((tz if i < nt else s, w(d + 4 * i)))
        res = collections.Counter(); ex = collections.defaultdict(list); s.snd_list = []
        for Z, off in out:
            if Z is None or off + 4 > Z.n: res['zone absente ou hors zone'] += 1; continue
            sz = Z.slot_size(off); i = Z.unit_of(off)
            s.snd_list.append((Z.id, off, Z.w(off), sz, Z.addr(off, count=False)))
            k = ('vrac' if i is None else 'unité ' + (('tampon de variables de conception' if isinstance(Z.units[i][2], tuple)
                                                       else Z.units[i][2].split()[-1]))) + f' ({sz} octets)'
            res[k] += 1
            if len(ex[k]) < 5: ex[k].append((Z.rel, hex(off), hex(Z.addr(off, count=False))))
        s.snd = dict(total=len(out), classement=dict(res), exemples=dict(ex))

    # -- image native pour la comparaison avec le chargeur C (tools/loader/ldrtest, même format) --
    # EN: -- native image for the comparison with the C loader (tools/loader/ldrtest, same format) --
    def dump_zone(s, f):
        f.write(struct.pack('<III', s.id, s.n, s.arena_size)); f.write(s.native); f.write(s.arena)
        f.write(struct.pack('<I', len(s.units)))
        for i, (st, en, t) in enumerate(s.units):
            nm = ('dsg' if isinstance(t, tuple) else t).encode()
            f.write(struct.pack('<IIIH', st, en, s.unat[i], len(nm))); f.write(nm)
        f.write(struct.pack('<I', len(s.dirtab)))
        for o, a in s.dirtab.items(): f.write(struct.pack('<IQ', o, a))
        sl = getattr(s, 'snd_list', [])
        f.write(struct.pack('<I', len(sl)))
        for z, off, ident, sz, a in sl: f.write(struct.pack('<IIIIQ', z, off, ident, sz, a))

    # -- mesures --
    # EN: -- measurements --
    def report(s):
        T = s.T; byt = collections.Counter(); nb = collections.Counter()
        for st, en, t in s.units:
            if isinstance(t, tuple): nb['tampon de variables de conception'] += 1; byt['tampon de variables de conception'] += s.dsgunits[t[1]][1]['sizeN']; continue
            k = 'mot pointeur (T *)' if T.parse(t)[0] in ('ptr', 'fn') else t
            nb[k] += 1; byt[k] += T.sizeN(t)
        pwctx = collections.Counter(s.PW[st][1] for st, en, t in s.units if not isinstance(t, tuple) and T.parse(t)[0] in ('ptr', 'fn'))
        dead = sum(min(en, s.n) - st for st, en, t in s.units)
        R = dict(zone=s.rel, taille_fichier=s.n, pointeurs=len(s.PTR),
                 natif=dict(tampon=s.n, arene=s.arena_size, total=((s.n + 15) & ~15) + s.arena_size,
                            octets_32_recopies=dead, vrac=s.n - dead, croissance_pct=round(100 * s.arena_size / s.n, 2)),
                 unites=len(s.units), imbriquees=dict(s.nested), recouvrements_partiels=len(s.partial),
                 instances_par_type=nb.most_common(), octets_natifs_par_type=byt.most_common(40),
                 mots_pointeurs_isoles_par_contexte=pwctx.most_common(15),
                 imbriquees_autre_type=[(list(k), v) for k, v in s.nestx.most_common(20)],
                 vrac=s.bulk, scalaires_conflits=dict((f'{a}/{b}', c) for (a, b), c in s.SCconf.items()),
                 tableaux_scalaires_ajoutes=dict(s.extra),
                 repertoire=dict(pointeurs=len(s.dirtab)), orphelins=len(s.orphans),
                 orphelins_ex=[(hex(o), s.G['claim'].get(o)) for o in s.orphans[:8]],
                 dispositions=dict(alias_anonymes=len(T._alias or {}), collisions=getattr(T, 'alias_collisions', 0),
                                   noms_de_champs_differents=sorted(T.mismatch)),
                 evenements_sonores=getattr(s, 'snd', None),
                 compteurs=dict(s.cnt), exemples={k: v for k, v in s.ex.items()}, verification=s.verif,
                 temps_walk_s=round(s.twalk, 1))
        return R


def compare_snapshot(rel, snap, zi):
    """Zone relogée par le .ptr (relog.py de l'étude) = mémoire du jeu, sauf les mots que le jeu réécrit.
    EN: Area relocated by the .ptr (relog.py of the study) = game memory, except the words the game rewrites."""
    sys.path.insert(0, HERE); cwd = os.getcwd(); os.chdir(HERE)
    try:
        import relog
        from snapmem import Mem
        m = Mem(snap); B, E = relog.zones(m)
        area, ints, exts = relog.load(rel)
        relog.relocate(area, ints, B, 1)
        mem = m.read(B[zi], len(area)); ps = set(o for _, o in ints)
        nd = sum(1 for o in range(0, len(area) - 3, 4) if area[o:o + 4] != mem[o:o + 4])
        ndp = sum(1 for o in ps if area[o:o + 4] != mem[o:o + 4])
        return dict(instantane=snap, zone=zi, mots=len(area) // 4, mots_differents=nd, dont_pointeurs=ndp,
                    pct=round(100 * nd / (len(area) // 4), 3))
    finally: os.chdir(cwd)


def dump(path, Z, zones):
    """--dump FICHIER : image native de toutes les zones traduites (tampon, arène, unités, répertoire, événements
    sonores) et pointeurs externes du niveau (mot, taille du champ natif, cible), au format de tools/loader/ldrtest.c,
    pour la comparaison octet par octet avec le chargeur C (adresses : zone z à (z + 1) << 36).

    EN: --dump FILE: native image of all translated areas (buffer, arena, units, directory, sound events) and
    external pointers of the level (word, size of the native field, target), in the format of
    tools/loader/ldrtest.c, for the byte-by-byte comparison with the C loader (addresses: area z at
    (z + 1) << 36)."""
    with open(path, 'wb') as f:
        f.write(b'R3LD' + struct.pack('<I', len(Z)))
        for z in Z: z.dump_zone(f)
        lv = zones.get(1); ex = lv.G['EXTS'] if lv is not None else []
        f.write(struct.pack('<I', len(ex)))
        for o, a, to, ta in ex:
            Za, Zt = zones.get(a), zones.get(ta)
            f.write(struct.pack('<IIIIQIQ', a, o, ta, to, Za.addr(o, count=False) if Za else 0,
                                Za.slot_size(o) if Za else 0, Zt.addr(to, count=False) if Zt else 0))


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('-')]
    snap = None
    if '--snap' in sys.argv: snap = sys.argv[sys.argv.index('--snap') + 1]; args = [a for a in args if a != snap]
    if '--dump' in sys.argv: args = [a for a in args if a != sys.argv[sys.argv.index('--dump') + 1]]
    rel = args[0]
    zones = {}
    order = ['fix'] if rel == 'fix' else ['fix', os.path.join(os.path.dirname(rel), 'transit'), rel] \
        if os.path.basename(rel) != 'transit' else ['fix', rel]
    M = R3ENV + "/pc/Gamedatabin" if PC else \
        os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../RaymanXBLA_Extracted/GAMEDATABIN')) if HD else \
        DATA.split('=', 1)[1] if DATA else R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
    if PC and snap: sys.exit('--snap : instantanés rppc du jeu Mac seulement')
    order = [r for r in order if os.path.exists(os.path.join(M, r + '.lvl')) and os.path.getsize(os.path.join(M, r + '.lvl')) > 4]
    Z = []
    for r in order:                       # unités et arènes de toutes les zones d'abord (tables croisées) | EN: units and arenas of all areas first (cross tables)
        t0 = time.time(); Z.append(Zone(r, zones)); print(f'  {r} : walk + unités {time.time() - t0:.1f} s', file=sys.stderr)
    for z in Z:
        t0 = time.time(); z.build_bulk(); z.build_arena(); z.verify(); z.inplace_ptrs(); z.dsg_fix_descs(); z.sound_events()
        print(f'  {z.rel} : traduction + vérification {time.time() - t0:.1f} s', file=sys.stderr)
    if '--dump' in sys.argv: dump(sys.argv[sys.argv.index('--dump') + 1], Z, zones)
    R = Z[-1].report()
    R['zones_traduites'] = [z.rel for z in Z]
    if snap:
        zi = {0: 0, 1: 1, 2: 2}[Z[-1].id]
        R['instantane'] = compare_snapshot(rel, snap, zi)
    json.dump(R, open(os.path.join(BUILD, f'loader_translate_{"pc_" if PC else "hd_" if HD else "hdmac_" if DATA else ""}{rel.replace("/", "_")}.json'), 'w'), indent=1,
              ensure_ascii=False, default=str)
    pr(R)


def pr(R):
    n = R['natif']
    print(f"{R['zone']} : {R['taille_fichier']} octets, {R['pointeurs']} pointeurs ; zones traduites {R['zones_traduites']}")
    print(f"  natif : tampon {n['tampon']} + arène {n['arene']} = {n['total']} octets (+{n['croissance_pct']} %) ; "
          f"recopiés (32 bits) {n['octets_32_recopies']}, vrac {n['vrac']}")
    print(f"  unités recopiées {R['unites']} ; imbriquées {R['imbriquees']} ; recouvrements partiels {R['recouvrements_partiels']}")
    print('  par type :', R['instances_par_type'][:25])
    print('  mots pointeurs isolés par contexte :', R['mots_pointeurs_isoles_par_contexte'][:10])
    print('  imbriquées d\'un autre type (unité, instance, type du champ) :', R['imbriquees_autre_type'][:12])
    print('  vrac :', R['vrac'], 'conflits de taille', R['scalaires_conflits'])
    print('  tableaux scalaires ajoutés :', R['tableaux_scalaires_ajoutes'])
    print('  répertoire :', R['repertoire'], 'orphelins', R['orphelins'], R['orphelins_ex'])
    print('  dispositions 32 bits / natives :', R['dispositions'])
    print('  événements sonores :', R['evenements_sonores'])
    print('  compteurs :')
    for k, v in sorted(R['compteurs'].items()): print(f'    {k} : {v}', R['exemples'].get(k, '')[:3] if k in R['exemples'] else '')
    v = R['verification']
    print('  VÉRIFICATION : contrôles', v['controles'], 'erreurs', v['erreurs'] or 0, v['exemples'][:4])
    print('    aller-retour natif → 32 bits (ordre du fichier) :', v['aller_retour'])
    if 'instantane' in R: print('  instantané :', R['instantane'])


if __name__ == '__main__':
    main()
