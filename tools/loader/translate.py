"""Traducteur DE RÉFÉRENCE d'une zone (.lvl/.ptr du Mac, 32 bits gros-boutiste) vers la disposition native 64 bits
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
traduction de sa cible) et retraduction de l'image native vers 32 bits gros-boutiste (= la zone du fichier, sauf
mots listés). Option --snap DOSSIER : compare la zone relogée par le .ptr à la mémoire de l'instantané rppc.

  python3 tools/loader/translate.py fix
  python3 tools/loader/translate.py intro_15/intro_15 [--snap /Volumes/r3env/snap/01012a90_0]

Entrées : walk.py (importé tel quel par runpy, sys.argv réglé ; schéma compris), build/loader_layouts.json (i386) et
build/loader_layouts_arm64.json (native_layouts.py). Sortie : build/loader_translate_<zone>.json (mesures)."""
import sys, os, io, json, struct, runpy, bisect, collections, re, types, contextlib, time

HERE = os.path.dirname(os.path.abspath(__file__)); BUILD = os.path.normpath(os.path.join(HERE, '..', '..', 'build'))
WALK = os.path.join(HERE, 'walk.py')
N = json.load(open(os.path.join(BUILD, 'loader_layouts_arm64.json')))   # native_layouts.py
SCN = {'char': 1, 'signed char': 1, 'unsigned char': 1, '_Bool': 1, 'short': 2, 'unsigned short': 2, 'int': 4,
       'unsigned int': 4, 'long': 8, 'unsigned long': 8, 'float': 4, 'double': 8, 'long long': 8,
       'unsigned long long': 8}
SIGNED = {'char', 'signed char', 'short', 'int', 'long', 'long long'}
UNKNOWN_NAMES = re.compile(r'^(a?Unknown|aPad|a_?ucUnknown|aUnk|pad|a_?cPad)', re.I)
ZBASE = lambda z: (z + 1) << 36
VERB = '-v' in sys.argv


# ---- walk.py ----------------------------------------------------------------------------------------------------
class _Main(types.ModuleType):
    """Module __main__ de substitution pour le second parcours : les fonctions du schéma (ia.py) lisent
    __main__.field, PTR, AREA_ID, M."""
    def __init__(s, G): super().__init__('__main__'); s._G = G
    def __getattr__(s, k):
        try: return s._G[k]
        except KeyError: raise AttributeError(k)


def run_walk(rel):
    """walk.py ZONE (sans le modifier), puis second parcours avec field() enveloppé pour relever le type de chaque
    scalaire et de chaque mot pointeur rencontré (walk ne garde que les débuts d'instances de structures)."""
    old = sys.argv; sys.argv = ['walk.py', rel]
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out): ns = runpy.run_path(WALK, run_name='__main__')
    finally: sys.argv = old
    G = ns['field'].__globals__
    parse = G['parse']; area = G['area']; orig = G['field']; n = len(area)
    SC = {}        # décalage → taille de l'élément scalaire (0 : octet d'un champ inconnu)
    SCconf = collections.Counter()
    PW = {}        # décalage d'un mot pointeur → (type, contexte)
    UN = {}        # instance d'union → type

    def wfield(off, t, ctx, fields=None, base=None):
        p = parse(t)
        if 0 <= off < n:
            if p[0] == 'sc':
                s = p[1]
                if s == 1 and UNKNOWN_NAMES.match(ctx.split('.')[-1]): s = 0
                if SC.get(off, s) != s: SCconf[(SC[off], s)] += 1
                SC[off] = s
            elif p[0] in ('ptr', 'fn'): PW.setdefault(off, (t, ctx))
            elif p[0] == 'rec' and p[1].startswith('union '): UN.setdefault(off, p[1])
        return orig(off, t, ctx, fields, base)
    G['field'] = wfield
    G['inst'].clear(); G['stack'].clear(); G['rejects'].clear()
    oldmain = sys.modules.get('__main__'); sys.modules['__main__'] = _Main(G)
    try: G['run'](G['roots'])
    finally: sys.modules['__main__'] = oldmain; G['field'] = orig
    # tableaux scalaires lus au curseur (walk._arr ne pose pas de racine pour un type scalaire) : tables des
    # banques d'animations (même boucle que walk.py) et décalages d'événements sonores du fixe (compte juste avant)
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
class Types:
    def __init__(s, G):
        s._parse = G['parse']; s.L = G['L']; s._sn = {}; s._s32 = {}; s._need = {}; s._pc = {}; s._alias = None; s.mismatch = set()
    def parse(s, t):
        """parse() de walk, nom d'enregistrement normalisé : les types de champs disent « (anonymous at …) », les
        dispositions « (unnamed at …) » (walk ne visite donc pas ces unions anonymes)."""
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
        modifiés depuis) ; elles sont appariées par position dans l'enregistrement parent."""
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
        r = (s.sizeN(p[1]) * p[2] if p[0] == 'arr' else 8 if p[0] in ('ptr', 'fn') else
             N[s.nk(p[1])][0] if p[0] == 'rec' and s.nk(p[1]) in N else 0 if p[0] == 'rec' else
             SCN.get(s.sc_name(t), p[1]) if p[0] == 'sc' else 0)
        s._sn[t] = r; return r
    def alignN(s, t):
        p = s.parse(t)
        if p[0] == 'arr': return s.alignN(p[1])
        if p[0] in ('ptr', 'fn'): return 8
        if p[0] == 'rec': return N[s.nk(p[1])][2] if s.nk(p[1]) in N else 1
        return max(1, s.sizeN(t))
    def need(s, rec):
        """Disposition native différente de la disposition 32 bits (taille ou décalages) : à recopier."""
        if rec not in s._need:
            r2 = s.parse(rec)[1]; a = s.L.get(r2); b = N.get(s.nk(r2))
            s._need[rec] = bool(a and b) and (a[0] != b[0] or [f[0] for f in a[1]] != [f[0] for f in b[1]])
        return s._need[rec]
    def fields(s, rec):
        """Champs appariés (décalage 32, type 32, décalage natif, type natif, nom)."""
        a = s.L[rec][1]; b = N[s.nk(rec)][1]
        if [x[2] for x in a] != [y[2] for y in b]: s.mismatch.add(rec)
        return [(x[0], x[1], y[0], y[1], x[2]) for x, y in zip(a, b)]


def T_isptr(T, t): return T.parse(t)[0] in ('ptr', 'fn')


# ---- traduction d'une zone ---------------------------------------------------------------------------------------
class Zone:
    def __init__(s, rel, zones):
        t0 = time.time()
        d = run_walk(rel)
        s.__dict__.update(d); s.zones = zones; zones[s.id] = s
        s.T = Types(s.G); s.n = len(s.area); s.base = ZBASE(s.id)
        s.arena_base = s.base + ((s.n + 15) & ~15)
        s.cnt = collections.Counter(); s.ex = collections.defaultdict(list)
        s.twalk = time.time() - t0
        s.build_units()

    def note(s, k, ex=None, n=1):
        s.cnt[k] += n
        if ex is not None and len(s.ex[k]) < 6: s.ex[k].append(ex)

    def w(s, o): return struct.unpack_from('>I', s.area, o)[0]

    # -- unités recopiées --
    def build_units(s):
        T = s.T; cand = []
        for off, ts in s.G['inst'].items():
            for t in ts:
                if T.need(t): cand.append((off, off + s.size32_inst(t, off), t))
        for off, t in s.UN.items():
            if T.need(t): cand.append((off, off + T.size32(t), t))
        s.dirptr = []
        for off, (t, ctx) in s.PW.items():
            if off < s.dirend and ctx == 'racine': continue      # pointeur du répertoire : lu au curseur
            cand.append((off, off + 4, t))
        cand.sort(key=lambda c: (c[0], -(c[1] - c[0])))
        units = []; nested = collections.Counter(); s.partial = []; s.nestx = collections.Counter()
        for c in cand:
            if units and c[0] < units[-1][1]:
                u = units[-1]
                if c[1] <= u[1]:
                    if c[0] == u[0] and c[2] == u[2]: continue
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
                s.partial.append((c, u)); s.note('unité tronquée (recouvrement partiel)', (u[2], hex(u[0]), c[2], hex(c[0])))
                units[-1] = (u[0], c[0], u[2])
            units.append(c)
        s.units = units; s.nested = nested
        s.ustart = [u[0] for u in units]
        # arène : ordre du fichier, alignements natifs
        cur = 0; s.unat = []
        for st, en, t in units:
            a = T.alignN(t); cur = (cur + a - 1) & ~(a - 1); s.unat.append(cur); cur += T.sizeN(t)
        s.arena_size = cur
        s.inunit = bytearray(s.n)
        for st, en, t in units: s.inunit[st:min(en, s.n)] = b'\1' * (min(en, s.n) - st)

    def size32_inst(s, t, off):
        """Taille d'une instance dans le fichier : DNM_stDynamics n'a que les blocs annoncés par ulEndFlags
        (DNM_fn_ulDynamicsSize, src/dnm/dnm.c ; même règle que schema/ia.py) ; la copie native garde la taille
        native complète (champs absents à zéro)."""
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
    def mapN(s, t, r, want=False, path=None):
        """→ (décalage natif, début de champ ?, type du champ visé si want). path (liste) reçoit les types
        (normalisés) qui commencent exactement à r, du plus extérieur au plus intérieur."""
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
        """Inverse : décalage natif → décalage 32 bits."""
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
                return f[0] + s.mapI(f[1], rN - f[2])
            best = None
            for f in fl:
                if f[1] == 'bitfield': continue
                if f[2] <= rN < f[2] + max(1, T.sizeN(f[3])): best = f
            if best is None: return rN
            return best[0] + s.mapI(best[1], rN - best[2])
        return rN

    def addr(s, off, count=True):
        """Adresse native de la traduction du décalage off de cette zone."""
        i = s.unit_of(off)
        if i is None: return s.base + off
        st, en, t = s.units[i]
        if off == st: return s.arena_base + s.unat[i]
        rN, ok, _ = s.mapN(t, off - st)
        if count:
            s.note('cibles intérieures')
            if not ok: s.note('cibles intérieures hors début de champ', (hex(off), t, hex(st)))
        return s.arena_base + s.unat[i] + rN

    def inv_addr(s, a):
        """Adresse native → (zone, décalage du fichier)."""
        z = (a >> 36) - 1; Z = s.zones.get(z)
        if Z is None: return None
        if a < Z.arena_base: return z, a - Z.base
        r = a - Z.arena_base
        i = bisect.bisect_right(Z.unat, r) - 1
        st, en, t = Z.units[i]
        return z, st + Z.mapI(t, r - Z.unat[i])

    # -- valeur d'un pointeur --
    def ptrval(s, fo, ctx):
        v = s.w(fo)
        if fo in s.PTR:
            Zt = s.zones.get(s.PTR[fo])
            if Zt is None: s.note('cible dans une zone non traduite', (hex(fo), s.PTR[fo])); return 0
            return Zt.addr(v)
        if v == 0: return 0
        if v == 0xcdcdcdcd: s.note('0xcdcdcdcd → NULL', ctx); return 0
        s.note('pointeur non relogé non nul (copié, étendu par zéros)', (ctx, hex(v))); return v

    # -- recopie d'une valeur 32 bits gros-boutiste en natif petit-boutiste --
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
                    s.tr_unknown(f, T.size32(ft32), buf, no + oN, rn + '.' + fn); continue
                s.tr(ft32, ftN, f, buf, no + oN, rn + '.' + fn)
            return
        if p[0] in ('ptr', 'fn'):
            struct.pack_into('<Q', buf, no, s.ptrval(fo, ctx)); s.note('pointeurs traduits'); return
        if p[0] == 'sc':
            s32 = p[1]; sN = T.sizeN(tN); nm = T.sc_name(t32)
            if s32 == 4 and fo in s.PTR: s.note('mot relogé dans un champ scalaire (non traduit)', ctx)
            if fo + s32 > s.n: return
            if s32 == 1: buf[no] = s.area[fo]; return
            v = int.from_bytes(s.area[fo:fo + s32], 'big')
            if sN > s32:
                if nm in SIGNED and v >> (8 * s32 - 1): v -= 1 << (8 * s32)
                s.note(f'scalaire élargi {s32}→{sN} ({nm})')
                buf[no:no + sN] = (v & ((1 << (8 * sN)) - 1)).to_bytes(sN, 'little')
            else:
                buf[no:no + s32] = v.to_bytes(s32, 'little')

    def tr_unknown(s, f, n, buf, no, ctx):
        """Champ inconnu (aUnknown/aPad, octets) : copié tel quel puis retourné par mot de 4 aligné."""
        raw = bytearray(s.area[f:f + n])
        for k in range(0, n):
            if (f + k) % 4 == 0 and k + 4 <= n:
                raw[k:k + 4] = raw[k:k + 4][::-1]; s.note('octets inconnus retournés par mot (unités)', n=4)
                if (f + k) in s.PTR: s.note('mot relogé dans un champ inconnu (non traduit)', ctx)
        rest = n - 4 * sum(1 for k in range(n) if (f + k) % 4 == 0 and k + 4 <= n)
        if rest: s.note('octets inconnus laissés tels quels (unités)', n=rest)
        buf[no:no + n] = raw

    def union_member(s, rec, fo):
        """Membre retenu pour traduire une union : celui qui a un pointeur à chaque mot relogé, sinon le premier."""
        T = s.T; fl = T.fields(rec); n = T.L[rec][0]
        reloc = [k for k in range(0, n, 4) if (fo + k) in s.PTR]
        if reloc:
            for f in fl:
                if all(s.mapN(f[1], k, want=True)[2] is not None and T.parse(s.mapN(f[1], k, want=True)[2])[0] in ('ptr', 'fn')
                       for k in reloc if k < T.size32(f[1])) and any(k < T.size32(f[1]) for k in reloc):
                    return f
        return fl[0]

    def tr_union(s, rec, fo, buf, no, ctx):
        f = s.union_member(rec, fo)
        s.note('unions traduites (membre ' + f[4] + ')')
        n32 = s.T.L[rec][0]; m32 = s.T.size32(f[1])
        s.tr(f[1], f[3], fo, buf, no + f[2], ctx + '.' + f[4])
        if m32 < n32:   # octets de l'union au-delà du membre retenu : mots retournés
            s.tr_unknown(fo + m32, n32 - m32, buf, no + f[2] + s.T.sizeN(f[3]), ctx)

    # -- vrac (tampon de la zone) --
    def build_bulk(s):
        nat = bytearray(s.area); n = s.n; inu = s.inunit
        cov = bytearray(n)              # octets du vrac typés
        swaps = []                      # (décalage, taille) retournés
        conf = 0
        for off, sz in sorted(s.SC.items()):
            if inu[off]: continue
            if sz == 0: continue        # inconnu : traité avec le reste
            if off + sz > n: continue
            if any(cov[off:off + sz]): conf += sz; continue
            cov[off:off + sz] = b'\1' * sz
            if sz > 1: swaps.append((off, sz))
        unk_words = 0; unk_rest = 0
        o = 0
        # octets du vrac sans type : mot de 4 aligné entièrement non typé → retourné
        for o in range(0, n - 3, 4):
            if not (cov[o] or cov[o + 1] or cov[o + 2] or cov[o + 3] or inu[o] or inu[o + 1] or inu[o + 2] or inu[o + 3]):
                swaps.append((o, 4)); unk_words += 1
                cov[o:o + 4] = b'\2\2\2\2'
        for o in range(n):
            if not cov[o] and not inu[o]: unk_rest += 1
        for off, sz in swaps: nat[off:off + sz] = nat[off:off + sz][::-1]
        for (st, en, t) in s.units: nat[st:min(en, n)] = bytes(min(en, n) - st)   # recopiés : morts dans le tampon
        s.native = nat; s.swaps = swaps
        s.bulk = dict(vrac=n - sum(1 for b in inu if b), types=sum(1 for b in cov if b == 1),
                      inconnus_par_mot=4 * unk_words, inconnus_restants=unk_rest, conflits_de_taille=conf)

    def build_arena(s):
        s.arena = bytearray(s.arena_size)
        for i, (st, en, t) in enumerate(s.units):
            s.lim = min(en, s.n)
            s.tr(t, t, st, s.arena, s.unat[i], s.PW[st][1] if st in s.PW and T_isptr(s.T, t) else t)
        # pointeurs du répertoire et mots relogés hors unité
        s.dirtab = {}; s.orphans = []
        for o in sorted(s.PTR):
            if s.inunit[o]: continue
            c = s.G['claim'].get(o)
            if o < s.dirend or (c and c[1] == 'racine'): s.dirtab[o] = s.ptrval(o, 'répertoire')
            else: s.orphans.append(o)

    # -- auto-vérification --
    def verify(s):
        """1) relecture champ par champ de chaque unité ; 2) retraduction native → 32 bits gros-boutiste."""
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
                a = struct.unpack_from('<Q', s.arena, no)[0]; v = s.w(fo); checked['pointeurs'] += 1
                if fo in s.PTR:
                    Zt = s.zones.get(s.PTR[fo])
                    if Zt is None: return
                    if a != Zt.addr(v, count=False): bad['pointeur ≠ adresse de la cible'] += 1; exb.append((hex(fo), ctx))
                    back = s.inv_addr(a)
                    if back != (s.PTR[fo], v): bad['retraduction du pointeur'] += 1; exb.append((hex(fo), ctx, back, v))
                    else: struct.pack_into('>I', out, fo, back[1])
                else:
                    if a != (0 if v == 0xcdcdcdcd else v): bad['pointeur non relogé'] += 1
                    struct.pack_into('>I', out, fo, a & 0xffffffff)
                return
            if p[0] == 'sc':
                s32 = p[1]; sN = T.sizeN(tN)
                if fo + s32 > s.n: return
                fv = int.from_bytes(s.area[fo:fo + s32], 'big')
                nv = int.from_bytes(s.arena[no:no + sN], 'little')
                if T.sc_name(t32) in SIGNED and sN > s32 and fv >> (8 * s32 - 1):
                    ok = nv == fv + ((1 << (8 * sN)) - (1 << (8 * s32)))
                else: ok = nv == fv
                checked['scalaires'] += 1
                if not ok: bad['scalaire relu ≠ fichier'] += 1; exb.append((hex(fo), ctx))
                out[fo:fo + s32] = (nv & ((1 << (8 * s32)) - 1)).to_bytes(s32, 'big')

        def unk(f, n, no):
            raw = bytearray(s.arena[no:no + n])
            for k in range(n):
                if (f + k) % 4 == 0 and k + 4 <= n: raw[k:k + 4] = raw[k:k + 4][::-1]
            out[f:f + n] = raw; checked['octets inconnus'] += n

        for i, (st, en, t) in enumerate(s.units): lim[0] = min(en, s.n); chk(t, t, st, s.unat[i], t)
        for o, a in s.dirtab.items():   # répertoire : retraduit par la table
            if o in s.PTR and s.PTR[o] in s.zones:
                back = s.inv_addr(a) if a else None
                if back == (s.PTR[o], s.w(o)): struct.pack_into('>I', out, o, back[1])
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
    def sound_events(s):
        """PLD_g_d_ulFixSoundEventOffsets (fixe) ; PLD_tdstLevelMisc.d_ulSoundEventOffsets (niveau : les
        ulNbTransitionSoundEvents premiers visent la zone de transition). Chaque décalage du fichier est traduit en
        adresse native du champ (identifiant gardé tel quel) ; classement : début de champ d'une unité recopiée, vrac
        dans un tampon de variables de conception (disposition native à recalculer), autre vrac."""
        G = s.G; w = s.w; out = []
        if s.id == 0:
            c = [o for o, v in G['claim'].items() if v == ('typé', 'racine', 'unsigned int[]')]
            if c: out = [(s, w(w(c[0]) + 4 * i)) for i in range(w(c[0] - 4))]
        elif s.id == 1 and 'PLD_tdstLevelMisc' in G['ROOTS']:
            m = G['ROOTS']['PLD_tdstLevelMisc']; nl = w(m + 0x28); nt = w(m + 0x2c); d = w(m + 0x30)
            tz = s.zones.get(2)
            for i in range(nl + nt):
                out.append((tz if i < nt else s, w(d + 4 * i)))
        dsg = []
        for o, ts in G['inst'].items():
            if 'struct tdstDsgVar' in ts: dsg.append((w(o), w(o) + w(o + 8)))
            if 'struct tdstDsgMem' in ts:
                try: dv = w(w(o)); sz = w(dv + 8)
                except struct.error: continue
                for k in (4, 8):
                    if w(o + k): dsg.append((w(o + k), w(o + k) + sz))
        res = collections.Counter(); ex = collections.defaultdict(list)
        for Z, off in out:
            if Z is None: res['zone de transition absente'] += 1; continue
            i = Z.unit_of(off)
            if i is not None:
                st, en, t = Z.units[i]; path = []
                rN, ok, ft = Z.mapN(t, off - st, want=True, path=path)
                k = ('unité, début de champ' if ok else 'unité, intérieur de champ') + f' ({t.split()[-1]})'
                if ft is not None and Z.T.sizeN(ft) < 8 and not any(x.startswith('union ') for x in path):
                    k += ' [champ natif < 8 octets]'
            elif Z is s and any(a <= off < b for a, b in dsg): k = 'vrac : tampon de variables de conception'
            else: k = 'vrac : autre (hors instance recopiée)'
            res[k] += 1
            if len(ex[k]) < 5: ex[k].append((Z.rel, hex(off), hex(Z.addr(off, count=False))))
        s.snd = dict(total=len(out), classement=dict(res), exemples=dict(ex))

    # -- mesures --
    def report(s):
        T = s.T; byt = collections.Counter(); nb = collections.Counter()
        for st, en, t in s.units:
            k = 'mot pointeur (T *)' if T.parse(t)[0] in ('ptr', 'fn') else t
            nb[k] += 1; byt[k] += T.sizeN(t)
        pwctx = collections.Counter(s.PW[st][1] for st, en, t in s.units if T.parse(t)[0] in ('ptr', 'fn'))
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
    """Zone relogée par le .ptr (relog.py de l'étude) = mémoire du jeu, sauf les mots que le jeu réécrit."""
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


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('-')]
    snap = None
    if '--snap' in sys.argv: snap = sys.argv[sys.argv.index('--snap') + 1]; args = [a for a in args if a != snap]
    rel = args[0]
    zones = {}
    order = ['fix'] if rel == 'fix' else ['fix', os.path.join(os.path.dirname(rel), 'transit'), rel] \
        if os.path.basename(rel) != 'transit' else ['fix', rel]
    M = "/Volumes/r3env/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
    order = [r for r in order if os.path.exists(os.path.join(M, r + '.lvl')) and os.path.getsize(os.path.join(M, r + '.lvl')) > 4]
    Z = []
    for r in order:                       # unités et arènes de toutes les zones d'abord (tables croisées)
        t0 = time.time(); Z.append(Zone(r, zones)); print(f'  {r} : walk + unités {time.time() - t0:.1f} s', file=sys.stderr)
    for z in Z:
        t0 = time.time(); z.build_bulk(); z.build_arena(); z.verify(); z.sound_events()
        print(f'  {z.rel} : traduction + vérification {time.time() - t0:.1f} s', file=sys.stderr)
    R = Z[-1].report()
    R['zones_traduites'] = [z.rel for z in Z]
    if snap:
        zi = {0: 0, 1: 1, 2: 2}[Z[-1].id]
        R['instantane'] = compare_snapshot(rel, snap, zi)
    json.dump(R, open(os.path.join(BUILD, f'loader_translate_{rel.replace("/", "_")}.json'), 'w'), indent=1,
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
    print('    aller-retour natif → 32 bits gros-boutiste :', v['aller_retour'])
    if 'instantane' in R: print('  instantané :', R['instantane'])


if __name__ == '__main__':
    main()
