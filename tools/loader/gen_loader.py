"""Génère les tables C du chargeur natif (port/loader/) depuis le schéma (walk.py + schema/(*.py)), la disposition
32 bits des fichiers (build/loader_layouts.json, layouts.py) et une disposition native 64 bits
(build/loader_layouts_<cible>.json, native_layouts.py) :

  port/loader/r3_loader_tables.h          identifiants (types, champs, règles), indépendant de la cible ;
  port/loader/r3_loader_tables_<cible>.c  tables : types (tailles 32 bits et natives, alignement), enregistrements,
                                          champs (décalage 32, décalage natif, genre, annotation), annotations du
                                          schéma, constantes du schéma (paramètres des nœuds de l'IA, variables de
                                          conception, éléments géométriques, banques d'animations, SAI), sentinelles.

  python3 tools/loader/gen_loader.py [--cible=arm64] [--empreintes]

Les annotations simples (type réel, tableau de longueur fixe ou lue dans un ou deux champs de l'instance) sont
mises en table ; les autres (fonctions Python du schéma) correspondent à des fonctions C écrites à la main dans
port/loader/r3_loader_rules.c, appelées par indice (R3L_FN_*). Chaque fonction Python est reconnue par son
empreinte (source) : si le schéma change, la génération s'arrête et désigne la règle C à revoir (--empreintes
affiche les empreintes courantes). Les racines (lecture au curseur de PLD) sont écrites à la main dans
r3_loader_rules.c (miroir de fix_roots, level_roots, transit_roots de walk.py).

EN: Generates the C tables of the native loader (port/loader/) from the schema (walk.py + schema/(*.py)), the
32-bit layout of the files (build/loader_layouts.json, layouts.py) and a native 64-bit layout
(build/loader_layouts_<cible>.json, native_layouts.py):

  port/loader/r3_loader_tables.h          identifiers (types, fields, rules), target-independent;
  port/loader/r3_loader_tables_<cible>.c  tables: types (32-bit and native sizes, alignment), records,
                                          fields (offset 32, native offset, kind, annotation), schema
                                          annotations, schema constants (parameters of the AI nodes, design
                                          variables, geometric elements, animation banks, SAI), sentinels.

  python3 tools/loader/gen_loader.py [--cible=arm64] [--empreintes]

Simple annotations (float type, array of fixed length or read from one or two fields of the instance) are put
in tables; the others (Python functions of the schema) correspond to C functions written by hand in
port/loader/r3_loader_rules.c, called by index (R3L_FN_*). Each Python function is recognized by its
fingerprint (source): if the schema changes, generation stops and points out the C rule to review
(--empreintes prints the current fingerprints). The roots (read at the PLD cursor) are written by hand in
r3_loader_rules.c (mirror of fix_roots, level_roots, transit_roots of walk.py)."""
import sys, os, io, re, json, runpy, contextlib, hashlib, inspect, collections

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
BUILD = os.path.join(ROOT, 'build')
OUT = os.path.join(ROOT, 'port', 'loader')
CIBLE = next((a.split('=', 1)[1] for a in sys.argv[1:] if a.startswith('--cible=')), 'arm64')
ZONE_VIDE = 'ballmap/transit'      # zone vide : walk.py s'importe sans parcours (schéma et dispositions seulement) | EN: empty area: walk.py is imported without traversal (schema and layouts only)

# ---- fonctions du schéma → fonctions C (r3_loader_rules.c) -------------------------------------------------------
# Fonctions nommées : nom Python → nom C. Lambdas : clé d'annotation → spécification.
# EN: ---- schema functions → C functions (r3_loader_rules.c) --------------------------------------------------------
# Named functions: Python name → C name. Lambdas: annotation key → specification.
FN_C = {
    'linked_object': 'linked_object', 'objects_table_target': 'objects_table_target',
    'visualset_lods': 'visualset_lods', 'cine_actor_union': 'cine_actor_union',
    '_vertex_transparency': 'vertex_transparency', '_col_elements': 'col_elements',
    '_union_secteur': 'union_secteur', 'node_param': 'node_param', 'dsg_default': 'dsg_default',
    'ipt_keywords': 'ipt_keywords', 'sai_data': 'sai_data', 'sai_value': 'sai_value',
    '_octree_faces': 'octree_faces', '_octree_bases': 'octree_bases',
}
CNT_C = {'nb_nodes': 'nb_nodes'}           # longueurs calculées par une fonction | EN: lengths computed by a function
# lambdas (clé → spécification) :
#   ('fn', nom C[, param])                      fonction C ;
#   ('arr', type, [champs], signe, facteur)     (type, somme des champs) ;
#   ('cnt', [champs|décalage], taille, signe)   longueur d'un tuple (type, lambda)
# EN: lambdas (key → specification):
# ('fn', C name[, param])                     C function;
# ('arr', type, [fields], sign, factor)       (type, sum of the fields);
# ('cnt', [fields|offset], size, sign)        length of a tuple (type, lambda)
LAMBDA = {
    'FON_tdstGeneral.d_stLanguages': ('arr', 'struct FON_tdstLanguageTexts', ['uwNbLanguages']),
    'FON_tdstLanguageTexts.d_szTexts': ('arr', 'char *', ['uwNbTexts']),
    'FON_tdstMiscTexts.d_szTexts': ('arr', 'char *', ['uwNbTexts']),
    'RND_tdstRandomStructure.p_ulTable': ('arr', 'unsigned int', ['ulSizeOfTable']),
    'VID_tdstVideoList.d_stVideos': ('arr', 'struct VID_tdstVideo', ['ulNbVideos']),
    'PLD_tdstLevelMisc.d_p_stSOL': ('arr', 'struct SOL_tdstSOL_ *', ['ulNbSOL']),
    'PLD_tdstLevelMisc.d_ulSoundEventOffsets': ('arr', 'unsigned int', ['ulNbLevelSoundEvents', 'ulNbTransitionSoundEvents']),
    'PLD_tdstLevelTransitionObjects.d_p_stObjects': ('arr', 'struct GEO_tdstGeometricObject *', ['lNbObjects']),
    'PLD_tdstLevelTransitionObjects.d_p_vParams': ('arr', 'struct ISI_tdstISI *', ['lNbObjects']),
    'PLD_tdstLevelTransitionObjects.d_ucFlags': ('arr', 'unsigned char', ['lNbObjects']),
    'PLD_tdstLevelMisc.d_lOctreeFaceStamp': ('arr', 'int', ['ulNbOctreeFaceStamps']),
    'PLD_tdstTransitionObjects.d_p_stObjects': ('arr', 'struct GEO_tdstGeometricObject *', ['lNbObjects']),
    'PLD_tdstTransitionObjects.d_p_vParams': ('arr', 'struct ISI_tdstISI *', ['lNbObjects']),
    'PLD_tdstTransitionObjects.d_ucFlags': ('arr', 'unsigned char', ['lNbObjects']),
    'IPO_tdstInstanciatedPhysicalObject.d_hRadiosityTables': ('fn', 'radiosity_tables'),
    'GEO_tdstElementIndexedTriangles.d_stListOfFacesTripledIndexOfUV': ('fn', 'uv_tripled'),
    'GEO_tdstElementIndexedTriangles.aPad1c': ('fn', 'apad1c'),
    'GEO_tdstElementIndexedTriangles.d_xStripUVs': ('fn', 'strip_uvs'),
    'COL_tdstElementIndexedTriangles.d_stListOfEdges': ('fn', 'col_edges', 0),
    'COL_tdstElementIndexedTriangles.d_xListOfEdgesCoefficients': ('fn', 'col_edges', 1),
    'tdstState.h_LinkedMechanicsIdCard': ('fn', 'idcard_state'),
    'DNM_stDynamics.m_pCurrentIdCard': ('fn', 'idcard_dnm'),
    # longueurs (tuple (type, lambda)) :
    # EN: lengths (tuple (type, lambda)):
    'tdstAnim3d.p_stEvents': ('cnt', 0x0e, 1, 0),
    'tdstComport.d_stRules': ('cnt', ['ucNbRules'], 0, 0),
    'tdstScriptAI.d_stComport': ('cnt', ['ulNbComport'], 0, 0),
    'tdstListOfMacro.p_stMacro': ('cnt', ['ucNbMacro'], 0, 0),
    'tdstDsgVar.p_stDsgVarInfo': ('cnt', ['ucNbDsgVar'], 0, 0),
    'tdstList.d_hElements': ('cnt', ['ucMaxElements'], 0, 0),
    'tdstActionTable.d_stActionTableEntry': ('cnt', ['ucNbEntries'], 0, 0),
    'IPT_tdstInput.d_stEntryElementArray': ('cnt', ['ulNumberOfEntryElement'], 0, 0),
    'IPT_tdstInput.d_stSequence': ('cnt', 0x16cc, 2, 16),            # max(0, h16(base + 0x16cc))
}
# Empreintes (source normalisée) des fonctions et lambdas du schéma reprises en C : à mettre à jour (--empreintes)
# APRÈS avoir relu la règle C correspondante.
# EN: Fingerprints (normalized source) of the schema functions and lambdas ported to C: to be updated
# (--empreintes) AFTER rereading the corresponding C rule.
EMPREINTES = json.load(open(os.path.join(HERE, 'gen_loader_empreintes.json'))) \
    if os.path.exists(os.path.join(HERE, 'gen_loader_empreintes.json')) else {}

# Types et champs nommés dans le code C écrit à la main (règles, racines) : macros R3LT_*, R3LF_*.
# EN: Types and fields named in the hand-written C code (rules, roots): R3LT_*, R3LF_* macros.
RULE_TYPES = [
    'struct tdstEngineObject *', 'struct PO_tdstPhysicalObject *', 'struct IPO_tdstInstanciatedPhysicalObject *',
    'struct SECT_tdstSector *', 'struct GEO_tdstGeometricObject *', 'struct tdstEventDescription *',
    'struct tdstPlayanimLodPatch *', 'struct tdstState *', 'struct tdstComport *', 'int[4]', 'float *',
    'struct ISI_tdstISI *', 'struct GEO_tdstTripledIndex', 'short', 'struct COL_tdstElementIndexedTriangles *',
    'struct COL_tdstElementSpheres *', 'struct COL_tdstElementAlignedBoxes *', 'struct MTH3D_tdstVector', 'float',
    'struct SECT_tdstAnchorOfSectorInteractions', 'struct SECT_tdstAnchorOfSoundInteractions',
    'struct SECT_tdstAnchorOfSoundEvents', 'char *', 'struct tdstList', 'struct IPT_tdstEntryElement *',
    'struct IPT_tdstKeyWordElement', 'unsigned char *', 'unsigned short *', 'unsigned int', 'void *',
    'unsigned char', 'unsigned short', 'struct DNM_tdstMecBaseIdCard *',
    # racines
    # EN: roots
    'struct MAT_tdstTransformation *', 'char', 'struct FON_tdstGeneral', 'struct GAM_tdstLanguage',
    'struct GLI_tdstTexture_ *', 'struct IPT_tdstInput', 'struct IPT_tdstKeyName', 'struct RND_tdstRandomStructure',
    'struct TXT_tdstFont', 'struct VID_tdstVideoList', 'struct AI_tdstMusicMarkerSlot', 'int',
    'struct GLI_tdstMaterial_ *', 'struct PLD_tdstAnimSlot *', 'struct PLD_tdstAnimSlot', 'struct PLD_tdstLevelHeader',
    'struct PLD_tdstLevelWorlds', 'struct GAM_tdstSubMapPosition *', 'struct tdstAlways', 'struct tdstObjectType',
    'struct PLD_tdstLevelCharacters', 'struct tdstViewportManagement', 'struct tdstNodeCameraList',
    'struct tdstAnchorToFamilyList', 'struct tdstAnchorToAlwaysActiveCharacter',
    'struct tdstAnchorToNodeMainCharacter', 'struct HIE_tdstSuperObject *', 'struct PLD_tdstLevelMisc',
    'struct SAI_tdstInternalStructure', 'struct PLD_tdstLevelTransitionObjects', 'struct DEMO_tdstSOList *',
    'struct MAT_tdstTransformation', 'struct PLD_tdstFixCharacterTail', 'struct PLD_tdstTransitionWorlds',
    'struct PLD_tdstTransitionObjects', 'struct tdstEvent *', 'struct tdstDsgVar', 'struct tdstDsgMem',
    'struct tdstDsgVarInfo', 'struct DNM_stDynamics',
]
RULE_FIELDS = [
    ('struct HIE_tdstSuperObject', 'hLinkedObject'), ('struct DNM_stDynamics', 'ulEndFlags'),
    ('struct GEO_tdstElementIndexedTriangles', 'xNbFaces'), ('struct IPT_tdstEntryElement', 'ulNumberOfKeyWordElement'),
    ('struct PLD_tdstLevelMisc', 'ulNbLevelSoundEvents'), ('struct PLD_tdstLevelMisc', 'ulNbTransitionSoundEvents'),
    ('struct PLD_tdstLevelMisc', 'd_ulSoundEventOffsets'),
    ('struct tdstDsgVar', 'p_cDsgMemDefaultInit'), ('struct tdstDsgVar', 'p_stDsgVarInfo'),
    ('struct tdstDsgVar', 'ulSize'), ('struct tdstDsgVar', 'ucNbDsgVar'),
    ('struct tdstDsgMem', 'p_p_stDsgVar'), ('struct tdstDsgMem', 'p_cDsgMemBufferInit'),
    ('struct tdstDsgMem', 'p_cDsgMemBuffer'),
]


def ident(s):
    s = s.replace('struct ', '').replace('union ', 'U_').replace(' *', '_P').replace('*', '_P')
    s = re.sub(r'\[(\d+)\]', r'_A\1', s)
    return re.sub(r'[^A-Za-z0-9_]', '_', s)


def empreinte(f):
    try: src = inspect.getsource(f)
    except (OSError, TypeError): src = repr(f.__code__.co_code)
    return hashlib.sha1(re.sub(r'\s+', ' ', src).strip().encode()).hexdigest()[:12]


def charge_walk():
    old = sys.argv; sys.argv = ['walk.py', ZONE_VIDE]
    try:
        with contextlib.redirect_stdout(io.StringIO()): G = runpy.run_path(os.path.join(HERE, 'walk.py'), run_name='walk_gen')
    finally: sys.argv = old
    return G


def main():
    G = charge_walk()
    sys.path.insert(0, HERE)
    import translate
    translate.N = json.load(open(os.path.join(BUILD, f'loader_layouts_{CIBLE}.json')))
    N = translate.N
    T = translate.Types(G)
    L = G['L']; parse = G['parse']; size = G['size']; OVR = G['OVR']; SENT = G['SENTINELLES']
    ia = sys.modules.get('schema_ia')
    mods = {os.path.basename(f)[:-3]: f for f in G['SCHEMA_FILES']}
    # modules du schéma tels que walk.py les a chargés (fonctions de OVR)
    # EN: schema modules as walk.py loaded them (OVR functions)
    def modof(fn): return fn.__globals__.get('__name__', '')
    some = {modof(v).replace('schema_', ''): v.__globals__ for v in OVR.values() if callable(v)}
    G_ia = some['ia']; G_geo = some['geometrie']
    NODE_PARAM = G_ia['NODE_PARAM']; DSG_PTR = G_ia['DSG_PTR']; SAI_ARRAY = G_ia['SAI_ARRAY']
    IPT_ACTION_KW = G_ia['IPT_ACTION_KW']; GEO_ELT = G['GEO_ELT']; A3D = G['A3D_SLOT_TYPES']
    eng = 'struct tdstEngineObject_ *' if 'struct tdstEngineObject_' in L else 'struct tdstEngineObject *'

    # ---- annotations ---------------------------------------------------------------------------------------
    fns = []; fnidx = {}
    def fn_id(name):
        if name not in fnidx: fnidx[name] = len(fns); fns.append(name)
        return fnidx[name]
    anns = []          # (genre, type, fn, param, compte) | EN: (kind, type, fn, param, count)
    erreurs = []; emp_cour = {}
    def chk_emp(cle, f):
        e = empreinte(f); emp_cour[cle] = e
        if '--empreintes' not in sys.argv and EMPREINTES.get(cle) != e:
            erreurs.append(f'{cle} : fonction du schéma modifiée ou nouvelle (empreinte {e}) : relire la règle C, puis --empreintes')
    def field_of(rec, name):
        for fo, ft, fn in L[rec][1]:
            if fn == name: return fo, size(ft)
        raise KeyError(rec + '.' + name)
    def cnt_fields(rec, names, signbits=0, factor=1, clamp=0):
        fs = [field_of(rec, n) for n in names]
        return dict(k='champs', f=fs, sb=signbits, fac=factor, cl=clamp)
    extra_types = set()
    for key, o in OVR.items():
        rn, fname = key.split('.', 1)
        rec = 'struct ' + rn if 'struct ' + rn in L else 'union ' + rn
        if isinstance(o, str):
            anns.append(dict(key=key, k='type', t=o)); extra_types.add(o); continue
        if isinstance(o, tuple):
            et, n = o; extra_types.add(et)
            if not callable(n): c = dict(k='const', n=n)
            else:
                q = n.__qualname__; cl = dict(zip(n.__code__.co_freevars, [x.cell_contents for x in (n.__closure__ or [])]))
                m = modof(n)
                if q == '_n.<locals>.<lambda>' and m == 'schema_objets': c = cnt_fields(rec, [cl['name']])
                elif q == '_s16.<locals>.f': c = cnt_fields(rec, [cl['name']], 16)
                elif n.__name__ in CNT_C: chk_emp(key, n); c = dict(k='fn', fn=fn_id(CNT_C[n.__name__]))
                elif key in LAMBDA and LAMBDA[key][0] == 'cnt':
                    chk_emp(key, n); _, fl, sz, sb = LAMBDA[key]
                    c = cnt_fields(rec, fl, sb) if isinstance(fl, list) else dict(k='champs', f=[(fl, sz)], sb=sb, fac=1, cl=1 if sb else 0)
                else: erreurs.append(f'{key} : longueur non reconnue ({q})'); continue
            anns.append(dict(key=key, k='arr', t=et, c=c)); continue
        q = o.__qualname__; m = modof(o)
        cl = dict(zip(o.__code__.co_freevars, [x.cell_contents for x in (o.__closure__ or [])]))
        if q == '_seq.<locals>.<lambda>' and m == 'schema_geometrie':
            extra_types.add(cl['t'])
            anns.append(dict(key=key, k='arr', t=cl['t'], c=cnt_fields(rec, [cl['champ']], 8 * cl['octets'], cl['facteur'], 1)))
        elif q == '_dnm_bloc.<locals>.f':
            anns.append(dict(key=key, k='dnm', t=G_ia['_DNM_TYPES'][fname], param=cl['fin_bloc']))
        elif q == '_dsgmem_buf.<locals>.f':
            chk_emp(key, o); anns.append(dict(key=key, k='fn', fn=fn_id('dsgmem_buf'), param=1 if cl['champ'] == 'p_cDsgMemBuffer' else 0))
        elif o.__name__ in FN_C:
            chk_emp(key, o); anns.append(dict(key=key, k='fn', fn=fn_id(FN_C[o.__name__]), param=0))
        elif key in LAMBDA:
            chk_emp(key, o); spec = LAMBDA[key]
            if spec[0] == 'fn': anns.append(dict(key=key, k='fn', fn=fn_id(spec[1]), param=spec[2] if len(spec) > 2 else 0))
            elif spec[0] == 'arr':
                extra_types.add(spec[1]); anns.append(dict(key=key, k='arr', t=spec[1], c=cnt_fields(rec, spec[2])))
            else: erreurs.append(f'{key} : spécification {spec[0]} inattendue')
        else: erreurs.append(f'{key} : annotation non reconnue ({q}, module {m}) : ajouter une règle C')
    # fonctions de règles nommées dans les fonctions Python appelées (nb_nodes) et sans annotation directe
    # EN: rule functions named in the called Python functions (nb_nodes) and without a direct annotation
    for f in ['nb_nodes']: fn_id(f)
    if '--empreintes' in sys.argv:
        json.dump(emp_cour, open(os.path.join(HERE, 'gen_loader_empreintes.json'), 'w'), indent=1, sort_keys=True)
        print('empreintes écrites :', len(emp_cour))
    if erreurs:
        print('ERREURS :'); [print('  ' + e) for e in erreurs]; sys.exit(1)

    # ---- univers des types ---------------------------------------------------------------------------------
    # EN: ---- universe of types ---------------------------------------------------------------------------------
    rule_types = list(RULE_TYPES) + [eng] + list(NODE_PARAM.values()) + list(DSG_PTR.values()) + list(SAI_ARRAY.values()) \
        + ['struct ' + v + ' *' for v in GEO_ELT.values()] + [t for t in A3D] + [t + ' *' for t in A3D] \
        + [t[:-2] for t in SAI_ARRAY.values()] + [t for d in SENT for t in []]
    seeds = set(rule_types) | extra_types | {a['t'] for a in anns if a.get('t')}
    # types des champs : seulement les enregistrements atteignables
    # EN: field types: only the reachable records
    todo = list(seeds); types = set(); recs = set()
    while todo:
        t = todo.pop()
        if t in types: continue
        types.add(t)
        p = parse(t)
        if p[0] == 'ptr' and p[1] != 'fn': todo.append(p[1])
        elif p[0] == 'arr': todo.append(p[1])
        elif p[0] == 'rec':
            r = p[1]; recs.add(r)
            for fo, ft, fn in L.get(r, (0, []))[1]:
                if ft != 'bitfield': todo.append(ft)
            if T.nk(r) in N:
                for fo, ft, fn in N[T.nk(r)][1]:
                    if ft != 'bitfield': todo.append(ft)
    types.add('void')
    tnames = [''] + sorted(types)                          # 0 : aucun type ; ordre des noms (départage des unités) | EN: 0: no type; name order (tie-break of the units)
    tid = {t: i for i, t in enumerate(tnames)}
    rnames = sorted(recs); rid = {r: i for i, r in enumerate(rnames)}

    # ---- chaînes -------------------------------------------------------------------------------------------
    # EN: ---- strings -------------------------------------------------------------------------------------------
    pool = bytearray(); soff = {}
    def S(s):
        s = re.sub(r' at /[^ )]*/src/', ' at src/', s)     # types anonymes : pas de chemin de la machine | EN: anonymous types: no machine path
        if s not in soff: soff[s] = len(pool); pool.extend(s.encode() + b'\0')
        return soff[s]
    S('')

    # ---- types ---------------------------------------------------------------------------------------------
    SIGNED = translate.SIGNED
    trows = []
    for t in tnames:
        if not t: trows.append((0, 'R3L_VOID', 0, 0, 0, 0, 0, 1)); continue
        p = parse(t); fl = []; ref = 0; cnt = 0
        if p[0] == 'sc':
            k = 'R3L_SC'
            if T.sc_name(t) in SIGNED: fl.append('R3L_TF_SIGNED')
        elif p[0] in ('ptr', 'fn'):
            k = 'R3L_PTR'; pointee = p[1] if p[0] == 'ptr' else 'fn'
            pp = parse(pointee) if pointee not in ('fn', 'void') else (pointee,)
            if not (pointee in ('void', 'fn') or pp[0] in ('void', 'fn')): fl.append('R3L_TF_TYPED')
            if pp[0] == 'ptr': fl.append('R3L_TF_PP')
            if pp[0] == 'rec' and pp[1] not in L: fl.append('R3L_TF_PREC_UNK')
            if p[0] == 'fn': fl.append('R3L_TF_FNTYPE')
            if p[0] == 'ptr' and p[1] not in ('void', 'fn'): fl.append('R3L_TF_SLOTROOT')   # walk.fix_slot_roots
            ref = tid.get(pointee, 0) if pointee != 'fn' else 0
        elif p[0] == 'rec':
            k = 'R3L_REC'; ref = rid[p[1]]
            if p[1].startswith('union '): fl.append('R3L_TF_UNION')
        elif p[0] == 'arr':
            k = 'R3L_ARR'; ref = tid[p[1]]; cnt = p[2]
        else: k = 'R3L_VOID'
        trows.append((S(t), k, '|'.join(fl) or '0', ref, cnt, size(t), T.sizeN(t), T.alignN(t)))

    # ---- enregistrements et champs -------------------------------------------------------------------------
    # EN: ---- records and fields --------------------------------------------------------------------------------
    UNK = translate.UNKNOWN_NAMES
    countfield = G['countfield']
    annidx = {a['key']: i for i, a in enumerate(anns)}
    sents = [()]; sentidx = {}
    rrows = []; frows = []; fkey = {}
    for r in rnames:
        inL = r in L; inN = T.nk(r) in N
        sz32 = L[r][0] if inL else 0
        first = len(frows)
        fl = []
        if inL: fl.append('R3L_RF_INL')
        if inN: fl.append('R3L_RF_INN')
        if inL and inN and T.need(r): fl.append('R3L_RF_NEED')
        if r.startswith('union '): fl.append('R3L_RF_UNION')
        vlen = 0
        if inL:
            rn = r.split(' ', 1)[1]
            nat = T.fields(r) if inN else [(x[0], x[1], 0, x[1], x[2]) for x in L[r][1]]
            for o32, t32, oN, tN, fn in nat:
                key = rn + '.' + fn; ffl = []
                if t32 == 'bitfield':
                    ffl.append('R3L_FF_BITFIELD'); t32i = tNi = 0
                else:
                    t32i = tid[t32]; tNi = tid[tN]
                    vlen = max(vlen, o32 + max(1, min(4, size(t32))))
                if UNK.match(fn): ffl.append('R3L_FF_UNKNAME')
                q = parse(t32) if t32 != 'bitfield' else ('bf',)
                if UNK.match(fn) and q[0] == 'arr' and T.size32(q[1]) == 1: ffl.append('R3L_FF_UNKBYTES')
                if key == 'GEO_tdstGeometricObject.d_stListOfElements': ffl.append('R3L_FF_GEOLIST')
                cfo, cfs = -1, 0
                if fn.startswith(('d_', 'a_', 'd')):
                    cf = countfield(L[r][1], fn)
                    if cf is not None:
                        cfo = cf[0]; cfs = size([f for f in L[r][1] if f[0] == cf[0]][0][1])
                si = 0
                if key in SENT:
                    v = tuple(sorted(SENT[key]))
                    if v not in sentidx: sentidx[v] = len(sents); sents.append(v)
                    si = sentidx[v]
                fkey[(r, fn)] = len(frows)
                frows.append((S(fn), rid[r], o32, oN, t32i, tNi, '|'.join(ffl) or '0', annidx.get(key, -1), si, cfo, cfs))
        rrows.append((S(r), tid.get(r, 0), '|'.join(fl) or '0', sz32, N[T.nk(r)][0] if inN else 0,
                      N[T.nk(r)][2] if inN else 1, first, len(frows) - first, vlen))
    if T.mismatch: print('ATTENTION : noms de champs différents entre 32 bits et natif :', sorted(T.mismatch)[:8])
    sans_champ = [k for k in annidx if not any(('struct ' + k.split('.', 1)[0], k.split('.', 1)[1]) == x or
                                                 ('union ' + k.split('.', 1)[0], k.split('.', 1)[1]) == x for x in fkey)]
    if sans_champ: print('  annotations sans champ dans les dispositions (ignorées par walk.py) :', sans_champ[:10])

    # ---- sortie --------------------------------------------------------------------------------------------
    # EN: ---- output --------------------------------------------------------------------------------------------
    os.makedirs(OUT, exist_ok=True)
    gen = f'généré par tools/loader/gen_loader.py (schéma : walk.py + schema/(*.py) ; dispositions : loader_layouts.json et loader_layouts_{CIBLE}.json) : ne pas modifier'
    h = [f'/* r3_loader_tables.h — {gen.replace(f"loader_layouts_{CIBLE}.json", "loader_layouts_<cible>.json")}.',
         ' * Identifiants des types, champs et règles, communs à toutes les cibles (tables : r3_loader_tables_<cible>.c).',
         ' * EN: r3_loader_tables.h — generated by tools/loader/gen_loader.py (schema: walk.py + schema/(*.py); layouts:',
         ' * loader_layouts.json and loader_layouts_<cible>.json): do not edit.',
         ' * Identifiers of the types, fields and rules, common to all targets (tables: r3_loader_tables_<cible>.c). */',
         '#ifndef R3_LOADER_TABLES_H', '#define R3_LOADER_TABLES_H', '',
         f'#define R3L_NTYPES {len(tnames)}', f'#define R3L_NRECS {len(rnames)}', f'#define R3L_NFIELDS {len(frows)}',
         f'#define R3L_NANNS {len(anns)}', '']
    for t in sorted(set(rule_types)):
        if t in tid: h.append(f'#define R3LT_{ident(t)} {tid[t]}  /* {t} */')
        else: h.append(f'/* absent des dispositions : {t} */')
    h.append(f'#define R3LT_ROOT_ENGINE_OBJECT_P {tid[eng]}  /* {eng} */')
    h.append('')
    for r, fn in RULE_FIELDS: h.append(f'#define R3LF_{ident(r)}__{fn} {fkey[(r, fn)]}')
    h.append('')
    h.append('/* fonctions de règles (r3_loader_rules.c), appelées par indice')
    h.append(' * EN: rule functions (r3_loader_rules.c), called by index */')
    for i, f in enumerate(fns): h.append(f'#define R3L_FN_{f} {i}')
    h.append(f'#define R3L_NFNS {len(fns)}')
    h += ['', '#endif', '']
    open(os.path.join(OUT, 'r3_loader_tables.h'), 'w').write('\n'.join(h))

    garde = {'arm64': '__aarch64__', 'x86_64': '__x86_64__', 'armv7': '__arm__'}.get(CIBLE)
    taille_ptr = 4 if CIBLE == 'armv7' else 8
    c = [f'/* r3_loader_tables_{CIBLE}.c — {gen}. */', '#include "r3_loader_int.h"', '']
    if garde: c += [f'#if !defined({garde})', f'#error "tables du chargeur générées pour {CIBLE}"', '#endif']
    c += [f'_Static_assert(sizeof(void *) == {taille_ptr}, "chargeur natif : pointeurs de {taille_ptr} octets");', '']
    c.append(f'const char r3l_strings[{len(pool)}] =')
    s = pool.decode('latin-1')
    chunk = 100
    for i in range(0, len(s), chunk):
        part = s[i:i + chunk].replace('\\', '\\\\').replace('"', '\\"').replace('\0', '\\0')
        # \0 suivi d'un chiffre : séparer la chaîne pour éviter une séquence octale
        # EN: \0 followed by a digit: split the string to avoid an octal sequence
        part = re.sub(r'\\0(?=[0-7])', r'\\0""', part)
        c.append(f'    "{part}"')
    c[-1] += ';'
    c.append('')
    c.append('const r3l_type r3l_types[R3L_NTYPES] = {')
    for r in trows: c.append('    {%d, %s, %s, %d, %d, %d, %d, %d},' % r)
    c.append('};')
    c.append('const r3l_rec r3l_recs[R3L_NRECS] = {')
    for r in rrows: c.append('    {%d, %d, %s, %d, %d, %d, %d, %d, %d},' % r)
    c.append('};')
    c.append('const r3l_field r3l_fields[R3L_NFIELDS] = {')
    for r in frows: c.append('    {%d, %d, %d, %d, %d, %d, %s, %d, %d, %d, %d},' % r)
    c.append('};')
    c.append('const r3l_ann r3l_anns[R3L_NANNS] = {')
    for a in anns:
        k = {'type': 'R3L_ANN_TYPE', 'arr': 'R3L_ANN_ARR', 'fn': 'R3L_ANN_FN', 'dnm': 'R3L_ANN_DNM'}[a['k']]
        cn = a.get('c') or dict(k='none')
        if cn['k'] == 'const': cs = '{R3L_CNT_CONST, 0, {0, 0}, {0, 0}, 0, %d, 0}' % cn['n']
        elif cn['k'] == 'fn': cs = '{R3L_CNT_FN, 0, {0, 0}, {0, 0}, 0, 0, %d}' % cn['fn']
        elif cn['k'] == 'champs':
            f = cn['f'] + [(-1, 0)] * (2 - len(cn['f']))
            cs = '{R3L_CNT_FIELDS, %d, {%d, %d}, {%d, %d}, %d, %d, 0}' % (cn['sb'], f[0][0], f[1][0], f[0][1], f[1][1], cn['cl'], cn['fac'])
        else: cs = '{0, 0, {0, 0}, {0, 0}, 0, 0, 0}'
        c.append('    {%s, %d, %d, %d, %s},  /* %s */' % (k, tid.get(a.get('t'), 0) if a.get('t') else 0, a.get('fn', 0),
                                                      a.get('param', 0), cs, a['key']))
    c.append('};')
    c.append(f'const uint32_t r3l_sentinels[{len(sents)}][2] = {{')
    for v in sents: c.append('    {%d, 0x%xu},' % (len(v), v[0] if v else 0))
    c.append('};')
    assert all(len(v) <= 1 for v in sents), 'une seule valeur sentinelle par champ (étendre la table)'
    def tab(name, n, d, fmt=lambda t: str(tid[t])):
        c.append(f'const uint16_t {name}[{n}] = {{')
        c.append('    ' + ', '.join(fmt(d[i]) if i in d else '0' for i in range(n)))
        c.append('};')
    tab('r3l_node_param', 64, NODE_PARAM); tab('r3l_dsg_ptr', 64, DSG_PTR)
    tab('r3l_geo_elt', 16, {k: 'struct ' + v + ' *' for k, v in GEO_ELT.items()})
    tab('r3l_a3d_slot', 13, dict(enumerate(A3D)))
    tab('r3l_a3d_slot_p', 13, {i: t + ' *' for i, t in enumerate(A3D)})
    c.append('const uint32_t r3l_sai_array_size[%d] = {%s};' % (len(SAI_ARRAY), ', '.join(str(k) for k in SAI_ARRAY)))
    c.append('const uint16_t r3l_sai_array_type[%d] = {%s};' % (len(SAI_ARRAY), ', '.join(str(tid[v[:-2]]) for v in SAI_ARRAY.values())))
    c.append(f'const int r3l_nsai_array = {len(SAI_ARRAY)};')
    c.append('const uint8_t r3l_ipt_action_kw[256] = {' + ', '.join('1' if i in IPT_ACTION_KW else '0' for i in range(256)) + '};')
    c.append('')
    open(os.path.join(OUT, f'r3_loader_tables_{CIBLE}.c'), 'w').write('\n'.join(c))
    print(f'types {len(tnames)}, enregistrements {len(rnames)}, champs {len(frows)}, annotations {len(anns)} '
          f'(fonctions C {len(fns)}), sentinelles {len(sents) - 1}, lignes : en-tête {len(h)}, tables {len(c)}')


if __name__ == '__main__':
    main()
