"""Typage des pointeurs relogés (.ptr) par parcours du graphe des structures depuis les racines du chargeur,
avec les dispositions 32 bits des en-têtes C (layouts.json, layouts.py).
  walk.py fix                 → fix.lvl
  walk.py intro_15/intro_15   → niveau (pointeurs vers le fixe comptés, non suivis)
  walk.py --pc fix            → données PC (petit-boutistes, /Volumes/r3env/pc/Gamedatabin)
Options : --strict (pas d'heuristique de tableaux), --sans-schema (sans schema/*.py), --diag, --pc.

Ordre des octets : DÉTECTÉ sur chaque .lvl (docs/donnees_jeu.md : premier mot non nul parmi les deux premiers, petit
dans un seul des deux ordres), le .ptr suit l'ordre de son .lvl (contrôle : taille = 4 + 8 N + 16 × externes). Toutes
les lectures de la zone (w, h16, rd, ctx.w/h16/u16/field du schéma) passent par cet ordre (E).
Variante de disposition (VARIANTES) : choisie d'après l'ordre détecté (gros → mac, petit → pc ; seules paires connues)
et contrôlée sur la zone ; seule différence de disposition connue : le chemin de l'en-tête de niveau."""
import sys, json, re, struct, os, collections
from difflib import SequenceMatcher
M_MAC="/Volumes/r3env/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
M_PC="/Volumes/r3env/pc/Gamedatabin"
M_HD=os.environ.get("R3_HD_DATA","/Volumes/Crucial_X8/decomp/rayman3/RaymanXBLA_Extracted/GAMEDATABIN")   # Rayman 3 HD Xbox 360 (prototype ; variable R3_HD_DATA)
PC='--pc' in sys.argv
HD='--hd' in sys.argv
M=M_PC if PC else M_HD if HD else M_MAC
DATA=next((a.split('=',1)[1] for a in sys.argv[1:] if a.startswith('--data=')),None)   # autre dossier GAMEDATABIN
if DATA: M=DATA
# Variantes de disposition des fichiers .lvl (différences de STRUCTURE Mac/PC ; le reste est du contenu) :
#   chemin_niveau : champ de chemin de l'en-tête de niveau, zone+0x48 (_MAX_PATH : 1024 dans la couche Macdoze du
#                   Mac, 260 sous Windows ; PLD_fn_vLoadLevel lit 1024 × PLD_g_stBinaryInfo[0x378] octets sur Mac).
VARIANTES={'mac':{'ordre':'>','chemin_niveau':1024},
           'pc' :{'ordre':'<','chemin_niveau':260},
           'hd' :{'ordre':'>','chemin_niveau':260}}   # HD : prototype (tools/loader/hd_layouts.py)
_CI={}
def chemin(rel):
    """Chemin d'un fichier de M sans tenir compte de la casse (PC : BonusTXT, Mac : bonustxt)."""
    if rel in _CI: return _CI[rel]
    cur=M
    for part in rel.split('/'):
        nxt=os.path.join(cur,part)
        if not os.path.exists(nxt) and os.path.isdir(cur):
            c=[x for x in os.listdir(cur) if x.lower()==part.lower()]
            if c: nxt=os.path.join(cur,c[0])
        cur=nxt
    _CI[rel]=cur; return cur
def ordre(b):
    """'>' ou '<' : ordre des octets d'un .lvl (ou d'un .ptr) d'après ses deux premiers mots."""
    for i in (0,4):
        if len(b)<i+4: break
        be=int.from_bytes(b[i:i+4],'big'); le=int.from_bytes(b[i:i+4],'little')
        if be==0: continue
        if be<0x10000<=le: return '>'
        if le<0x10000<=be: return '<'
        raise ValueError(f'ordre des octets indécidable : {b[:8].hex()}')
    return '>' if not PC else '<'          # zone vide (mots nuls) : sans effet
ORDRES={}   # zone → ordre détecté
HERE=os.path.dirname(os.path.abspath(__file__)); BUILD=os.path.join(HERE,'..','..','build')
L=json.load(open(os.path.join(BUILD,'loader_layouts.json')))  # layouts.py
L_MAC=None
if HD:
    import copy
    sys.path.insert(0,HERE); import hd_layouts; L_MAC=copy.deepcopy(L); hd_layouts.appliquer(L)
SC={'char':1,'signed char':1,'unsigned char':1,'_Bool':1,'short':2,'unsigned short':2,'int':4,'unsigned int':4,
    'long':4,'unsigned long':4,'float':4,'double':8,'long long':8,'unsigned long long':8}
STRICT='--strict' in sys.argv
args=[a for a in sys.argv[1:] if not a.startswith('--')]
rel=args[0]
def loadarea(rel):
    """→ zone (sans le premier mot), {décalage: zone cible} des pointeurs internes, externes [(décalage, zone du
    mot, décalage cible, zone cible)] (MNC_tdstPtrExternal : mots écrits dans une AUTRE zone, déjà chargée)."""
    lv=open(chemin(rel+'.lvl'),'rb').read()
    e=ORDRES[rel]=ordre(lv)
    nbext=struct.unpack(e+'I',lv[:4])[0]; area=lv[4:]
    if not os.path.exists(chemin(rel+'.ptr')):
        # transit.lvl de 4 octets sans .ptr (8 niveaux Mac) : zone vide, aucun pointeur ; MNC ne la charge pas
        # (PLD_fn_vLoadLevel : p_cTransition NULL, fn_vSetLevelHasTransitionMemory(0))
        assert not area, rel
        return area,{},[]
    pt=open(chemin(rel+'.ptr'),'rb').read()
    n=struct.unpack(e+'I',pt[:4])[0]
    assert len(pt)==4+8*n+16*nbext, (rel,'taille du .ptr incohérente avec l\'ordre des octets du .lvl')
    ints={}
    for t,o in struct.iter_unpack(e+'II',pt[4:4+8*n]): ints[o]=t
    o=4+8*n
    exts=[struct.unpack_from(e+'IIII',pt,o+16*i) for i in range(nbext)]
    return area,ints,exts
area,PTR,EXTS=loadarea(rel); nbext=len(EXTS)
E=ORDRES[rel]; BO='big' if E=='>' else 'little'   # ordre des octets de la zone (struct, int.from_bytes)
_vn='hd' if HD else 'mac' if E=='>' else 'pc'
# --variante=mac|pc|hd : variante imposée (fichier d'un autre ordre que sa variante, ex. niveau Mac retourné en
# petit-boutiste par tools/pack, pour vérifier le retournement seul)
_vforce=next((a.split('=',1)[1] for a in sys.argv[1:] if a.startswith('--variante=')),None)
if _vforce: _vn=_vforce
VARIANTE=dict(VARIANTES[_vn],nom=_vn)
_U32=struct.Struct(E+'I'); _U16=struct.Struct(E+'H'); _S16=struct.Struct(E+'h')
EMPTY=not area
AREA_ID=0 if rel=='fix' else 2 if os.path.basename(rel)=='transit' else 1   # zones MNC : fixe 0, niveau 1, transition 2
def w(o): return _U32.unpack_from(area,o)[0]
# --- types -----------------------------------------------------------------------------------------------
_tc={}
def parse(t):
    """→ ('arr',elem,n) | ('ptr',pointee) | ('rec',name) | ('sc',size) | ('fn',) | ('void',) | ('enum',)"""
    if t in _tc: return _tc[t]
    t0=t; t=t.strip()
    r=None
    m=re.match(r'^(.*?)\s*((?:\[\d+\])+)$',t)
    anon=t.startswith(('struct ','union ')) and '(' in t
    if anon and not t.endswith(('*',']')): r=('rec',t)
    elif m and ('(' not in t or anon):
        dims=[int(x) for x in re.findall(r'\[(\d+)\]',m.group(2))]
        elem=m.group(1)+''.join(f'[{d}]' for d in dims[1:])
        r=('arr',elem,dims[0])
    elif r is None and ('(*)' in t or '(' in t) and not anon: r=('fn',) if t.endswith(')') and '(*)' in t else ('ptr','fn')
    elif r is None and t.endswith('*'): r=('ptr',t[:-1].strip())
    elif r is None and (t.startswith('struct ') or t.startswith('union ')):
        r=('rec',t)
    elif r is None and t.startswith('enum '): r=('sc',4)
    elif r is None and t=='void': r=('void',)
    elif r is None:
        t2=t.replace('const ','').replace('volatile ','').strip()
        r=('sc',SC.get(t2,4))
    _tc[t0]=r; return r
def size(t):
    p=parse(t)
    if p[0]=='arr': return size(p[1])*p[2]
    if p[0] in('ptr','fn'): return 4
    if p[0]=='rec': return L[p[1]][0] if p[1] in L else 0
    if p[0]=='sc': return p[1]
    return 0
# --- parcours ---------------------------------------------------------------------------------------------
claim={}          # décalage du mot -> (genre, type du conteneur.champ, type cible)
inst={}           # début d'instance -> set(types)
covered=bytearray(len(area))   # octets couverts par une instance typée
stack=[]
ext_to_fix=collections.Counter()
nheur=collections.Counter()
UNKNOWN_NAMES=re.compile(r'^(a?Unknown|aPad|a_?ucUnknown|aUnk|pad|a_?cPad)',re.I)
def push(off,t):
    if off<0 or off>=len(area): return
    s=inst.setdefault(off,set())
    if t in s: return
    s.add(t); stack.append((off,t))
def _core(n):
    n=re.sub(r'^(d_|a_|p_|ax_|h_?)+','',n)
    n=re.sub(r'^(st|p_st|x|ul|l|uw|w|uc|c|sz|df|h)(?=[A-Z])','',n)
    n=re.sub(r'^ListOf','',n)
    return n.lower()
def countfield(fields,pname):
    pc=_core(pname)
    for f in fields:
        m=re.match(r'^(?:u?[lwc]|uw|uc|x|s?w|ul|l)?(?:Nb|NumberOf|Number)(\w*)$',f[2])
        if not m or parse(f[1])[0]!='sc' or size(f[1])>4: continue
        cc=m.group(1).lower()
        if len(cc)>=3 and (cc in pc or pc in cc or cc.rstrip('s') in pc): return (f[0],f[2])
    return None
def ptrrun(v):
    """Longueur d'un tableau de pointeurs (T**) : mots relogés consécutifs (au moins 1)."""
    k=0
    while v+4*k+4<=len(area) and (v+4*k in PTR): k+=1
    return max(1,k)
# Racines données à une AUTRE zone : pointeur typé de cette zone vers la zone z (ex. niveau → transition). Une
# racine externe est (décalage, type, n) : n éléments de ce type à partir du décalage dans la zone z (comme une
# annotation (type, n)) ; n = None : tableau de pointeurs dont la longueur se lit dans la zone z (T**).
EXT_ROOTS=collections.defaultdict(list)
# Tableaux atteints (longueur connue) : début → {(type des éléments, n, contexte)} ; y compris les tableaux de
# scalaires désignés par un pointeur (décalages sonores, tables des banques, RND…), dont la longueur n'est écrite
# nulle part ailleurs. Écrit dans build/loader_claims_<zone>.json (clé arrays). Les scalaires lus au curseur dans
# le répertoire sont des racines 'T[n]'.
ARRAYS={}
# Tampons de variables de conception (tdstDsgVar.p_cDsgMemDefaultInit, tdstDsgMem.p_cDsgMemBuffer(Init)) : début →
# [(décalage, eDsgVarTypeId)] de toutes les variables, rempli par schema/ia.py (_champs_dsg) ; clé dsgbufs du JSON.
DSGBUFS={}
def ext_root(z,v,t,n,ctx):
    EXT_ROOTS[z].append((v,t,n,ctx))
def rd(off,sz):
    if sz==1: return area[off]
    if sz==2: return _U16.unpack_from(area,off)[0]
    return w(off)
def field(off,t,ctx,fields=None,base=None):
    p=parse(t)
    if p[0]=='arr':
        es=size(p[1])
        if es==0: return
        if parse(p[1])[0]=='sc': _scalar(off,es*p[2],ctx,t,fields is None); return
        for i in range(p[2]): field(off+i*es,p[1],ctx,None,None)
        return
    if p[0]=='rec':
        if p[1].startswith('union '):
            n=size(t)
            for o in range(off&~3,off+n,4):
                if o in PTR and o not in claim: claim[o]=('union',ctx,p[1])
            return
        push(off,p[1]); return
    if p[0] in('ptr','fn'):
        if off+4>len(area): return
        if EXT_SLOTS and off in EXT_SLOTS: EXT_SLOT_FIELD.setdefault(off,set()).add((ctx,t))
        if off in PTR:
            tgt_area=PTR[off]; v=w(off)
            pointee=p[1] if p[0]=='ptr' else 'fn'
            pp=parse(pointee) if pointee not in('fn','void') else (pointee,)
            kind='void' if pointee in('void','fn') or pp[0] in('void','fn') else 'typé'
            if off not in claim or claim[off][0]!='typé': claim[off]=(kind,ctx,pointee)
            if tgt_area!=AREA_ID and kind!='typé': ext_to_fix[kind]+=1; return
            if kind=='typé':
                n=1; tstar=False
                if not STRICT:
                    if pp[0]=='ptr':          # T** : tableau de pointeurs tant que les mots sont relogés ou nuls
                        tstar=True
                    elif fields is not None and ctx.split('.')[-1].startswith(('d_','a_','d')) :
                        cf=countfield(fields,ctx.split('.')[-1])
                        if cf is not None:
                            ft_=[f for f in fields if f[0]==cf[0]][0][1]; c=rd(base+cf[0],size(ft_)); c=c-0x10000 if size(ft_)==2 and c>=0x8000 else c
                            if 1<c<100000: n=c; nheur['compte voisin']+=1
                if tgt_area!=AREA_ID:
                    ext_to_fix[kind]+=1; ext_root(tgt_area,v,pointee,None if tstar else n,ctx); return
                if tstar:
                    n=ptrrun(v)
                    if n>1: nheur['T** suivi']+=1
                es=size(pointee) if pp[0]!='rec' or pp[1] in L else 0
                if pp[0]=='rec' and pp[1] not in L: return
                if n>1: ARRAYS.setdefault(v,set()).add((pointee,n,ctx))
                for i in range(n):
                    if es==0 and i>0: break
                    field(v+i*es,pointee,ctx+'*',None,None)
        return
    _scalar(off,size(t),ctx,t,fields is None)
def _scalar(off,n,ctx,t,cover):
    """Scalaires (n octets) : un mot relogé y est réclamé comme entier ; hors instance (racine, élément d'un
    tableau désigné par un pointeur), les octets comptent comme typés."""
    if cover and 0<=off<len(area): covered[off:off+n]=b'\x01'*len(covered[off:off+n])
    for o in range(off&~3,off+n,4):
        if o in PTR and o not in claim:
            claim[o]=('inconnu' if UNKNOWN_NAMES.match(ctx.split('.')[-1]) else 'entier',ctx,t)
OVR_ON='--sans-schema' not in sys.argv
GEO_ELT={13:'GEO_tdstElementDeformationSetInfo',1:'GEO_tdstElementIndexedTriangles',2:'GEO_tdstElementFaceMaps',3:'GEO_tdstElementSprites',4:'GEO_tdstElementTMeshes',
         5:'GEO_tdstElementPoints',6:'GEO_tdstElementLines',7:'GEO_tdstElementSpheres',8:'GEO_tdstElementAlignedBoxes',9:'GEO_tdstElementCones'}
def h16(o): return _S16.unpack_from(area,o)[0]
OVR={}
# Schéma : chaque fichier schema/<lot>.py définit OVR = { 'Type.champ' : annotation }. Une annotation est
#   'struct X *'                      type réel du champ (pointeur vers une instance) ;
#   ('struct X', N)                   le champ pointe un tableau de N instances (N entier ou fonction(ctx) -> entier) ;
#   fonction(ctx) -> l'un des deux    selon le contenu (discriminant) ; ctx.base = début de l'instance, ctx.w(o),
#                                     ctx.h16(o), ctx.b(o) lisent la zone, ctx.field('nom') lit un champ de l'instance ;
#   None (rendu par une fonction)     champ laissé non typé pour cette instance ;
#   [ 'struct X *', None, … ]         (rendu par une fonction) le champ pointe un tableau de pointeurs, un type par élément.
# ctx.fo / ctx.fname : décalage et nom du champ annoté (utile pour les unions anonymes, clé « Type. »).
# SENTINELLES = { 'Type.champ' : {valeurs} } : valeurs non relogées admises par le contrôle de forme.
import importlib.util, glob as _glob
class Ctx:
    def __init__(s,base,rec,fo=None,fname=None):
        s.base=base; s.rec=rec; s.fo=fo; s.fname=fname   # fo : décalage du champ annoté
        s.L=L
        if HD and rec in hd_layouts.PREFIXE:   # HD : le schéma lit les champs aux décalages Mac, après le nom
            s.base=base+hd_layouts.PREFIXE[rec]; s.L=L_MAC
    def w(s,o): return w(o)
    def h16(s,o): return _S16.unpack_from(area,o)[0]
    def u16(s,o): return _U16.unpack_from(area,o)[0]
    def b(s,o): return area[o]
    def field(s,name):
        for fo,ft,fn in s.L[s.rec][1]:
            if fn==name:
                n=size(ft); o=s.base+fo
                return area[o] if n==1 else _U16.unpack_from(area,o)[0] if n==2 else w(o)
        raise KeyError(s.rec+'.'+name)
    def area(s): return area
    def inptr(s,o): return o in PTR
    variante=VARIANTE   # différences de disposition par plateforme (VARIANTES), pour les annotations du schéma
SENTINELLES={}   # 'Type.champ' -> ensemble de valeurs non relogées admises dans ce champ pointeur (ex. {0xffffffff})
SCHEMA_FILES=sorted(_glob.glob(os.path.join(HERE,'schema','*.py')))
for _f in SCHEMA_FILES:
    _sp=importlib.util.spec_from_file_location('schema_'+os.path.basename(_f)[:-3],_f); _m=importlib.util.module_from_spec(_sp)
    _sp.loader.exec_module(_m)
    SENTINELLES.update(getattr(_m,'SENTINELLES',{}))
    for k,v in getattr(_m,'OVR',{}).items():
        if k in OVR: print('  ATTENTION : annotation en double',k,os.path.basename(_f))
        OVR[k]=v
rejects=collections.Counter(); REJ_ON='--novalid' not in sys.argv
def valid(off,rec,fields):
    # forme : un champ pointeur vaut 0 ou est relogé ; un champ entier/réel de 4 octets n'est jamais relogé
    for fo,ft,fn in fields:
        if ft=='bitfield': continue
        o=off+fo
        p=parse(ft)
        if o+max(1,min(4,size(ft)))>len(area): return False
        if p[0] in('ptr','fn'):
            if o&3: continue
            if w(o) not in (0,0xcdcdcdcd) and o not in PTR and w(o) not in SENTINELLES.get(rec.split(' ',1)[-1]+'.'+fn,()): return False
        elif p[0]=='sc' and size(ft)==4 and not (o&3):
            if o in PTR: return False
    return True
def visit(off,rec):
    if rec not in L: return
    sz,fields=L[rec]
    if REJ_ON and not valid(off,rec,fields):
        rejects[rec]+=1; return
    end=min(off+sz,len(area))
    for b in range(off,end): covered[b]=1
    rn=rec.split(' ',1)[1]
    for fo,ft,fn in fields:
        if ft=='bitfield': continue
        key=rn+'.'+fn
        if EXT_SLOTS and off+fo in EXT_SLOTS:
            o_=OVR.get(key) if OVR_ON else None
            EXT_SLOT_FIELD.setdefault(off+fo,set()).add((key,o_ if isinstance(o_,str) else ft))
        if OVR_ON and key in OVR:
            o=OVR[key]; t2=o(Ctx(off,rec,fo,fn)) if callable(o) else o
            if t2 is None and callable(o): continue
            if isinstance(t2,list):     # tableau de pointeurs hétérogène : un type de pointeur (ou None) par élément
                po=off+fo
                if po in PTR:
                    claim[po]=('typé',key,'void *[] discriminé')
                    if PTR[po]!=AREA_ID:
                        ext_to_fix['typé']+=1
                        for i,et in enumerate(t2):
                            if et: ext_root(PTR[po],w(po)+4*i,et,1,key+'[]')
                        continue
                    v=w(po)
                    for i,et in enumerate(t2):
                        if et and v+4*i+4<=len(area): field(v+4*i,et,key+'[]',None,None)
                continue
            if isinstance(t2,tuple):
                et,n=t2; n=n(Ctx(off,rec)) if callable(n) else n
                po=off+fo
                if po in PTR:
                    claim[po]=('typé',key,et+'[]')
                    if PTR[po]!=AREA_ID:
                        ext_to_fix['typé']+=1; ext_root(PTR[po],w(po),et,max(0,min(int(n),1<<20)),key+'[]'); continue
                    es=size(et); v=w(po)
                    if n!=1: ARRAYS.setdefault(v,set()).add((et,int(n),key))
                    for i in range(max(0,min(int(n),1<<20))):
                        if es==0 or v+i*es>=len(area): break
                        field(v+i*es,et,key+'[]',None,None)
                continue
            if t2: ft=t2
        if OVR_ON and key=='GEO_tdstGeometricObject.d_stListOfElements' and (off+fo) in PTR and (off+16) in PTR:
            if PTR[off+fo]!=AREA_ID or PTR[off+16]!=AREA_ID:      # listes dans une autre zone : non rencontré
                nheur['éléments géométriques dans une autre zone (non suivis)']+=1
                claim[off+fo]=('typé',key,'void *[] discriminé'); continue
            n=h16(off+38); tl=w(off+16); el=w(off+fo); claim[off+fo]=('typé',key,'void *[] discriminé')
            for i in range(max(0,min(n,4096))):
                if tl+2*i+2>len(area) or el+4*i+4>len(area): break
                et=GEO_ELT.get(h16(tl+2*i))
                if et: field(el+4*i,'struct '+et+' *',key+'[]',None,None)
            continue
        field(off+fo,ft,key,fields,off)
# Pointeurs externes (MNC_tdstPtrExternal) écrits DANS cette zone par une zone chargée ensuite (le niveau écrit
# dans sa zone de transition et dans le fixe) : mots nuls du fichier, absents du .ptr de la zone, que le traducteur
# doit aussi traiter. EXT_SLOTS : décalage → (zone source, zone cible, décalage cible) ; EXT_SLOT_FIELD : champs
# d'instances typées qui les contiennent (contrôle : chacun doit tomber dans un champ pointeur).
EXT_SLOTS={}; EXT_SLOT_FIELD={}
def _niveaux():
    """Niveaux de M ('dossier/niveau', noms en minuscules comme sur le Mac), ceux qui ont un .ptr."""
    return [d.lower()+'/'+d.lower() for d in sorted(os.listdir(M),key=str.lower)
            if os.path.isdir(os.path.join(M,d)) and os.path.exists(chemin(d.lower()+'/'+d.lower()+'.ptr'))]
def _ext_slots():
    if AREA_ID==1 or EMPTY: return
    if AREA_ID==2: srcs=[os.path.dirname(rel)+'/'+os.path.basename(os.path.dirname(rel))]
    else: srcs=_niveaux()
    for s_ in srcs:
        lv8=open(chemin(s_+'.lvl'),'rb').read(8); e=ordre(lv8)
        pt=open(chemin(s_+'.ptr'),'rb').read(); n=struct.unpack(e+'I',pt[:4])[0]
        ne=struct.unpack(e+'I',lv8[:4])[0]
        for i in range(ne):
            o,a,to,ta=struct.unpack_from(e+'IIII',pt,4+8*n+16*i)
            if a==AREA_ID: EXT_SLOTS.setdefault(o,set()).add((s_,ta,to))
_ext_slots()
ROOTS_EXT=[]   # racines données par une autre zone : (décalage, type, contexte d'origine) ; voir level_ext_roots
def run(roots):
    for off,t in roots: field(off,t,'racine')
    for off,t,ctx in ROOTS_EXT: field(off,t,ctx)
    while stack:
        off,t=stack.pop(); visit(off,t)
# --- racines ----------------------------------------------------------------------------------------------
# Simulation exacte du curseur (lot fixe, vague 17) : PLD_fn_vLoadFix (src/pld/pld_fix.c), PLD_fn_vLoadLevel et
# PLD_fn_vReadTransitionArea (src/pld/pld_load.c), PLD_fn_vReadAnimationsBanks (src/pld/pld.c). Une racine est
# (décalage, type) : un pointeur lu au curseur ('T *') ou une structure incluse copiée ('struct T').
ROOTS={}   # racines nommées : nom de la structure incluse lue au curseur → décalage dans la zone (pour les fonctions
           # du schéma : import __main__ ; __main__.ROOTS.get('PLD_tdstLevelMisc'))
def _named(R,c,t):
    R.append((c,t)); ROOTS[t.split()[-1]]=c
def bi(off):  # tailles de PLD_g_stBinaryInfo (valeurs Mac, relevées dans l'instantané)
    return {0x640:20,0x358:6876,0x350:256,0x6b8:220,0x728:4786,0x730:24,0x788:4,0x378:1,0x5c8:20,0x600:28,0x618:36,
            0x680:12,0x690:12,0x6a0:12,0x6d0:8,0x710:84,0x280:12,
            **(hd_layouts.BINARY_INFO if HD else {})}[off]
def _arr(R,c,et,n):
    """Pointeur lu au curseur vers un tableau de n éléments de type et (comme une annotation (et, n) du schéma) : le
    mot est réclamé tout de suite, les n éléments deviennent des racines (pas d'heuristique T**)."""
    if c not in PTR: return
    claim[c]=('typé','racine',et+'[]')
    if PTR[c]!=AREA_ID: ext_to_fix['typé']+=1; return
    v=w(c); es=size(et)
    ARRAYS.setdefault(v,set()).add((et,n,'racine'))
    if parse(et)[0]=='sc':                                            # tableau de scalaires : une racine T[n]
        if n>0: R.append((v,f'{et}[{n}]'))
        return
    for i in range(n): R.append((v+i*es,et))
def _sc(R,c,t,n=None):
    """Scalaires lus ou sautés au curseur (dans le répertoire) : racine typée t ou t[n] ; rend la taille."""
    if n is not None:
        if n<=0: return 0
        t=f'{t}[{n}]'
    R.append((c,t)); return size(t)
def _anchor(R,c,et):
    """Ancre de liste (PLD_M_vReadStruct, 12 octets) : premier, dernier (et *), nombre."""
    R.append((c,et+' *')); R.append((c+4,et+' *'))
def fix_roots():
    R=[(0x44,'struct MAT_tdstTransformation *')]                    # PLD_tdstFixHeader.ulUnknown44 → PLD_g_ulFixUnknown44,
                                                                      # relogé, non relu : cible = fin du répertoire, une
                                                                      # transformation identité (forme relevée, 84 octets)
    _sc(R,0,'unsigned int',4); _sc(R,0x10,'char',44); _sc(R,0x3c,'unsigned int',2)   # reste de PLD_tdstFixHeader
    c=0x48
    _named(R,c,'struct FON_tdstGeneral'); c+=bi(0x640)
    nlev=w(c); ndemo=w(c+4); c+=_sc(R,c,'unsigned int',2)              # ucNbLevelNames, ucNumberOfDemos
    c+=_sc(R,c,'char',bi(0x378)*(2*ndemo*12+nlev*30+3*30))           # noms des démos, de leurs niveaux, des niveaux, 3 noms
    c+=_sc(R,c,'unsigned char',4-(c&3))                              # toujours avancé (même aligné)
    nlang=w(c); c+=_sc(R,c,'unsigned int')
    _arr(R,c,'struct GAM_tdstLanguage',nlang); c+=4                  # GAM_g_stEngineStructure.d_stLanguages
    nt=w(c); c+=_sc(R,c,'unsigned int')
    for i in range(nt): R.append((c,'struct GLI_tdstTexture_ *')); c+=4
    c+=_sc(R,c,'unsigned int',nt)                                     # GLI_g_a_ulTextureChannel
    _named(R,c,'struct IPT_tdstInput'); c+=bi(0x358)
    nk=0                                                              # IPT_g_d_stKeyNames : fin uwKey = 0xFFFF
    if c in PTR and PTR[c]==AREA_ID:                                  # (IPT_fn_p_stFindKeyName), comprise
        while _U16.unpack_from(area,w(c)+12*nk)[0]!=0xFFFF: nk+=1
    _arr(R,c,'struct IPT_tdstKeyName',nk+1); c+=4
    for i in range(bi(0x350)//4): R.append((c,'struct IPT_tdstEntryElement *')); c+=4   # GAM_g_a_hDebugInputEntries
    nobj=w(c); c+=_sc(R,c,'unsigned int')                              # PLD_g_stLevelObjectList
    for i in range(nobj): R.append((c,'struct tdstEngineObject_ *' if 'struct tdstEngineObject_' in L else 'struct tdstEngineObject *')); c+=4
    _named(R,c,'struct RND_tdstRandomStructure'); c+=bi(0x6b8)
    nsnd=w(c); c+=_sc(R,c,'unsigned int')
    _arr(R,c,'unsigned int',nsnd); c+=4                               # PLD_g_d_ulFixSoundEventOffsets (non relogés)
    fs=area[c]; nf=area[c+1]; c+=_sc(R,c,'unsigned char',2)            # TXT_g_ucFontState, polices chargées
    for i in range(nf): R.append((c,'struct TXT_tdstFont')); c+=bi(0x728)
    if c&3: c+=_sc(R,c,'unsigned char',4-(c&3))
    if HD:                                                            # HD : second jeu de polices (FontRay, FontPADRay)
        nf2=area[c+1]; c+=_sc(R,c,'unsigned char',2)                    # deux octets (02 02 dans le fixe Xbox)
        for i in range(nf2): R.append((c,'struct TXT_tdstFont')); c+=bi(0x728)
        if c&3: c+=_sc(R,c,'unsigned char',4-(c&3))
    for i in range(fs): R.append((c,'struct GLI_tdstTexture_ *')); c+=4   # TXT_g_a_p_stFontTextures
    _named(R,c,'struct VID_tdstVideoList'); c+=bi(0x730)
    nm=w(c); c+=_sc(R,c,'unsigned int')                                # marqueurs de musique, utilisés en place
    for i in range(nm): R.append((c,'struct AI_tdstMusicMarkerSlot')); c+=40   # (SND_fn_p_stSetMusicMarkerSlots)
    nth,nmat=(hd_layouts.TEXTES_MENU,hd_layouts.MATERIAUX_MENU) if HD else (131,4+35)
    c+=_sc(R,c,'int',nth)                                             # M2D_g_a_lTextHandles (bi(0x788) = 4)
    for i in range(nmat): R.append((c,'struct GLI_tdstMaterial_ *')); c+=4   # matériaux du menu, icônes des pages
    ab=c; R.append((c,'struct PLD_tdstAnimSlot *')); c+=4
    return R,c,[(ab,0,1)]
def _has_transition():
    """fn_bLevelHasTransitionMemory : vrai si la zone de transition (transit.lvl) n'est pas vide."""
    f=chemin(os.path.dirname(rel)+'/transit.lvl')
    has=os.path.exists(f) and os.path.getsize(f)>4
    if has!=(w(0x44)!=0): print('  ATTENTION : transit.lvl et PLD_tdstLevelHeader.bTransitionMemory en désaccord')
    return has
def _variante_ok(c):
    """Contrôle de la variante sur la zone : le chemin est une chaîne terminée par 0 dans son champ ; après lui
    viennent GAM_g_bFreezeEngineAtReinit (0 ou 1), le nombre n de textures du fixe (≤ 1024) et les 1024 - n
    pointeurs de textures du niveau (relogés ou nuls)."""
    def compatible(c):
        if c+8>len(area) or w(c) not in (0,1) or w(c+4)>1024 or 0 not in area[0x48:c]: return False
        return all(o in PTR or w(o)==0 for o in range(c+8,min(len(area)-3,c+8+4*(1024-w(c+4))),4))
    ok=compatible(c)
    autres=[k for k,v in VARIANTES.items() if k!=VARIANTE['nom'] and compatible(0x48+v['chemin_niveau'])]
    if not ok: print(f"  ATTENTION : variante {VARIANTE['nom']} incohérente avec la zone (après le chemin : {w(c):#x} {w(c+4):#x}) ;"
                     f" variantes compatibles : {autres}")
def level_roots():
    has=_has_transition()
    R=[]; c=_sc(R,0,'struct PLD_tdstLevelHeader')                     # en-tête (0x48)
    c+=_sc(R,c,'char',bi(0x378)*VARIANTE['chemin_niveau'])           # chemin de la vignette (Mac 1024, PC 260)
    _variante_ok(c)
    c+=_sc(R,c,'unsigned int')                                        # GAM_g_bFreezeEngineAtReinit
    n=w(c); c+=_sc(R,c,'unsigned int')                                # PLD_fn_vReadTextures
    for i in range(1024-n): R.append((c,'struct GLI_tdstTexture_ *')); c+=4
    c+=_sc(R,c,'unsigned int',1024-n)                                 # GLI_g_a_ulTextureChannel
    if not has:
        R.append((c,'struct GLI_tdstTexture_ *')); c+=4              # GLI_g_p_stLightMapTexture
        R.append((c,'struct GLI_tdstTexture_ *')); c+=4              # GLI_BIG_GLOBALS->p_stTexture5a594 : relogé, sa
                                                                      # cible a la forme d'une texture (comme la précédente)
    _named(R,c,'struct PLD_tdstLevelWorlds'); c+=20
    R.append((c,'struct GAM_tdstSubMapPosition *')); c+=4             # GAM_g_p_stFirstSubMapPosition
    _named(R,c,'struct tdstAlways'); c+=bi(0x600)
    _named(R,c,'struct tdstObjectType'); c+=bi(0x618)
    _named(R,c,'struct PLD_tdstLevelCharacters'); c+=16
    if not has: _arr(R,c,'struct tdstViewportManagement',5); c+=4    # d_stViewportManagement (GAM_C_lMaxViewport)
    _named(R,c,'struct tdstNodeCameraList'); c+=bi(0x680)           # ancre sautée : liste des caméras (ses maillons
                                                                      # désignent l'ancre comme père)
    _named(R,c,'struct tdstAnchorToFamilyList'); c+=bi(0x280)       # ancres (PLD_M_vReadStruct) : racines typées,
    _named(R,c,'struct tdstAnchorToAlwaysActiveCharacter'); c+=bi(0x690)   # cibles possibles d'un hFather
    if not has: _named(R,c,'struct tdstAnchorToNodeMainCharacter'); c+=bi(0x6a0)   # a_pvList604 (MC_fn_hGetFirstMainCharNode)
    R.append((c,'struct HIE_tdstSuperObject *')); c+=4               # caméra de mise au point
    _named(R,c,'struct PLD_tdstLevelMisc'); c+=52
    _named(R,c,'struct SAI_tdstInternalStructure'); c+=bi(0x6d0)
    if not has: _named(R,c,'struct PLD_tdstLevelTransitionObjects'); c+=16
    nm=w(c); c+=_sc(R,c,'unsigned int')
    _arr(R,c,'struct GLI_tdstMaterial_ *',nm); c+=4                   # GLI_g_d_hVisualMaterials
    R.append((c,'struct DEMO_tdstSOList *')); c+=4                    # DEMO_g_p_stSOList
    nfc=w(c); c+=_sc(R,c,'unsigned int')                              # PLD_fn_vReadFixCharacters
    for i in range(nfc):
        R.append((c,'struct HIE_tdstSuperObject *')); c+=4
        R.append((c,'struct MAT_tdstTransformation')); c+=bi(0x710)
        R.append((c,'struct PLD_tdstFixCharacterTail')); c+=8
    ab=c; R.append((c,'struct PLD_tdstAnimSlot *')); c+=4
    fix_slot_roots(EXTS,1,'fixe(externe):')                            # cibles des mots écrits dans le fixe
    return R,c,[(ab,1,4)]                                             # banques 1 à 4
def transit_roots():
    """Zone de transition (PLD_fn_vReadTransitionArea) : lue au curseur depuis son début, sans en-tête."""
    R=[]; c=0
    _arr(R,c,'struct tdstViewportManagement',5); c+=4
    _named(R,c,'struct tdstAnchorToNodeMainCharacter'); c+=bi(0x6a0)   # a_pvList604 : cible des hFather des nœuds
    _named(R,c,'struct PLD_tdstTransitionWorlds'); c+=24
    _named(R,c,'struct PLD_tdstTransitionObjects'); c+=16
    for v,t,n,ctx in level_ext_roots(2): _ext_in(v,t,n,'niveau:'+ctx)
    return R,c,[]
def _ext_in(v,t,n,ctx):
    """Racine donnée par une autre zone (EXT_ROOTS de celle-ci) : n éléments de type t à partir de v."""
    if n is None: n=ptrrun(v)                                         # T** : longueur lue ici
    es=size(t)
    if n!=1: ARRAYS.setdefault(v,set()).add((t,n,ctx))
    for i in range(n if es else 1):
        if v+i*es<len(area): ROOTS_EXT.append((v+i*es,t,ctx))
def _opts(): return sorted(a for a in sys.argv[1:] if a in('--strict','--sans-schema','--novalid','--pc','--hd') or a.startswith(('--data=','--variante=')))
def _claims_json(src):
    """build/loader_claims_<zone>.json (Mac) ou build/loader_claims_pc_<zone>.json (--pc)."""
    # autre dossier (--data=) ou variante imposée : préfixe propre à ce couple, pour ne pas écraser les autres caches
    import zlib
    k=f'{DATA or ""}|{_vforce or ""}'
    pre="pc_" if PC else "hd_" if HD else (f"data{zlib.crc32(k.encode()):08x}_" if (DATA or _vforce) else "")
    return os.path.join(BUILD,f'loader_claims_{pre}{src.replace("/","_")}.json')
def _fresh_json(src,extra=()):
    """build/loader_claims_<src>.json de walk.py sur la zone src, refait s'il est périmé (ou d'autres options)."""
    import subprocess
    js=_claims_json(src)
    opts=_opts()
    deps=[os.path.abspath(__file__),os.path.join(BUILD,'loader_layouts.json'),chemin(src+'.lvl')]+SCHEMA_FILES+list(extra)
    ok=os.path.exists(js) and os.path.getmtime(js)>=max(map(os.path.getmtime,deps))
    if ok:
        dj=json.load(open(js)); ok=dj.get('options')==opts and 'ext_roots' in dj and 'ext_slots' in dj
    if not ok:
        subprocess.run([sys.executable,os.path.abspath(__file__),src]+opts,stdout=subprocess.DEVNULL,check=True)
        dj=json.load(open(js))
    return dj
def fix_slot_roots(exts,z,ctx0):
    """Racines de la zone z données par les pointeurs externes exts (MNC_tdstPtrExternal d'un niveau) écrits dans le
    FIXE : le type de la cible est celui du champ pointeur du fixe qui reçoit le mot (relevé par walk.py fix, clé
    ext_slots). Ex. HIE_tdstSuperObject.hVisualBoundingVolume d'un perso du fixe → sphère allouée en fin de niveau."""
    sl=None
    for o,a,to,ta in exts:
        if a!=0 or ta!=z: continue
        if sl is None:
            sl=_fresh_json('fix',[chemin(d+'.ptr') for d in _niveaux()])['ext_slots']
        for key,ft in sl.get(str(o),()):
            p=parse(ft)
            if p[0]=='ptr' and p[1] not in('void','fn'): ROOTS_EXT.append((to,p[1],ctx0+key))
def level_ext_roots(z):
    """Racines de la zone z (transition) données par le niveau du même dossier : pointeurs typés du niveau vers la
    zone z, relevés par walk.py sur le niveau (build/loader_claims_<niveau>.json, refait s'il est périmé). La zone
    de transition n'est désignée que par le niveau (le fixe ne la vise pas) ; elle ne désigne que le fixe et
    elle-même. Ce sont les objets et persos gardés d'un niveau à l'autre (PLD_fn_vMoveCharactersToTransitionWorld)."""
    d=os.path.dirname(rel); lvl=d+'/'+os.path.basename(d)
    dj=_fresh_json(lvl)
    fix_slot_roots(loadarea(lvl)[2],z,'fixe(externe):')      # mots du fixe que le niveau fait viser la transition
    return [tuple(r) for r in dj['ext_roots'].get(str(z),[])]
roots,dirend,banks=([],0,[]) if EMPTY else fix_roots() if AREA_ID==0 else transit_roots() if AREA_ID==2 else level_roots()
# banques d'animations (PLD_fn_vReadAnimationsBanks) : 13 emplacements par banque, puis un mot par emplacement
# occupé (ulStackSize non nul), dans l'ordre des emplacements ; l'emplacement s va dans la table 12 - s
# (fn_vChangeStorageBank). Longueur : PLD_tdstAnimSlot.ulNbElements (écarts entre les tables du fixe).
A3D_SLOT_TYPES=['struct tdstA3dGeneral','struct MTH3D_tdstVector','struct tdstA3dQuaternion','struct tdstA3dHierarchy',
                'struct tdstA3dNTTO','struct tdstA3dFrame','struct tdstA3dChannel','unsigned short','unsigned int',
                'struct tdstA3dKeyFrame','struct tdstEvent','struct PLA_tdstMorphTask','struct tdstPLA_DeformationElement']
# tdstEvent : A3D_g_p_vTable388, JAMAIS LU par l'exécutable Mac (seuls fn_vChangeStorageBank et
# fn_vReinitAnimsStackSizes l'écrivent, PLD_fn_vClearAnimationsBanks l'efface ; aucune autre référence à
# 0x20f388 ni à la ligne 2 de PLD_g_a_ulAnimBankSlotData). C'est le début de la pile des animations de la banque,
# où tdstAnim3d, leurs événements, descriptions et sous-animations sont rangés à la suite (relevé : fixe,
# intro_15, wood_11) : pas un tableau homogène (ulNbElements n'en est pas la longueur). Typé comme UN tdstEvent,
# l'objet qui s'y trouve dans toutes les zones (déjà atteint par tdstAnim3d.p_stEvents) ; PLA_tdstMorphTask : A3D_g_p_vTable384, PLA_C_ulMorphDataSize = 38
# (pla_doanim_v11.c) ; tdstPLA_DeformationElement : A3D_g_p_stDeformations (8 octets, champs nommés côté PLA)
for ab,first,cnt in banks:
    if ab in PTR:
        v=w(ab); o=v+bi(0x5c8)*13*cnt
        for i in range(13*cnt):
            roots.append((v+20*i,'struct PLD_tdstAnimSlot'))
            if w(v+20*i+8)!=0:
                et=A3D_SLOT_TYPES[i%13]; n=w(v+20*i+4)
                if i%13==10: roots.append((o,et+' *'))                # table 388 : un tdstEvent (voir plus haut)
                else:
                    R=[]; _arr(R,o,et,n); roots+=R
                o+=4
# mots relogés du répertoire lu au curseur qui ne sont ni une racine pointeur ni dans une structure incluse
_rooted={o for o in claim if o<dirend}                           # mots réclamés par _arr
for off,t in roots:
    if off>=dirend: continue
    if parse(t)[0] in('ptr','fn'): _rooted.add(off)
    else: _rooted.update(o for o in range(off&~3,off+size(t),4))
_unrooted=[o for o in range(0,dirend,4) if o in PTR and o not in _rooted]
print(f'  répertoire : {sum(1 for o in range(0,dirend,4) if o in PTR)} mots relogés, non racines : {len(_unrooted)}',
      [hex(o) for o in _unrooted[:8]])
run(roots)
tot=len(PTR)
kinds=collections.Counter(c[0] for c in claim.values())
if EMPTY: print(f'{rel}: zone vide (transit.lvl de 4 octets, sans .ptr) : aucun pointeur')
print(f'{rel}: taille {len(area)}, pointeurs internes {tot}, fin du répertoire {dirend:#x}')
print('  atteints', sum(kinds.values()), f'({100*sum(kinds.values())/max(tot,1):.1f} %)', dict(kinds))
# cibles intérieures au répertoire lu au curseur : chacune doit être le début d'une racine typée (ancres)
_dt=sorted({w(o) for o in PTR if PTR[o]==AREA_ID and w(o)<dirend})
_dtn=[t for t in _dt if t not in inst]
print(f'  cibles dans le répertoire : {len(_dt)}, début d\'instance typée : {len(_dt)-len(_dtn)}',
      sorted({t2 for t in _dt for t2 in inst.get(t,())}), [hex(t) for t in _dtn[:8]])
if EXT_SLOTS:
    def _isptr(ft,key): return parse(ft)[0] in('ptr','fn') or (OVR_ON and key in OVR)
    _ok=[o for o in EXT_SLOTS if any(_isptr(ft,k) for k,ft in EXT_SLOT_FIELD.get(o,()))]
    _ko=[o for o in EXT_SLOTS if o not in _ok]
    print(f'  pointeurs externes écrits dans cette zone par les niveaux : {len(EXT_SLOTS)} mots ; dans un champ '
          f'pointeur d\'instance typée : {len(_ok)}', collections.Counter(k for o in _ok for k,ft in EXT_SLOT_FIELD[o]).most_common(8),
          'hors champ pointeur :', [(hex(o),sorted(EXT_SLOT_FIELD.get(o,()))) for o in _ko[:6]])
if AREA_ID==1 and EXTS:
    _et=[(a,to) for o,a,to,ta in EXTS if ta==AREA_ID]
    _etok=sum(1 for a,to in _et if to in inst)
    _etko=[(a,hex(to)) for a,to in _et if to not in inst]
    print(f'  pointeurs externes de ce niveau vers lui-même (écrits dans le fixe ou la transition) : {len(_et)} ; cible = '
          f'début d\'instance typée : {_etok}', _etko[:6])
print('  dont vers une autre zone (fixe)', dict(ext_to_fix))
print('  octets couverts par des instances typées', sum(covered), f"({100*sum(covered)/max(len(area),1):.1f} %)")
print('  instances', len(inst), 'débuts à plusieurs types', sum(1 for s in inst.values() if len(s)>1))
print('  heuristiques', dict(nheur)); print('  instances rejetées (forme)', sum(rejects.values()), rejects.most_common(12))
tc=collections.Counter()
for o,s in inst.items():
    for t in s: tc[t]+=1
print('  types les plus fréquents', tc.most_common(25))
ck=collections.Counter((c[0],c[1]) for c in claim.values() if c[0]!='typé')
print('  champs non typés (genre, champ) :'); [print('    ',k,v) for k,v in ck.most_common(25)]
multi=collections.Counter(tuple(sorted(s)) for s in inst.values() if len(s)>1)
print('  conflits de types fréquents :'); [print('    ',k,v) for k,v in multi.most_common(10)]
json.dump({'claim':{str(k):v for k,v in claim.items()},'ext_roots':{str(z):r for z,r in EXT_ROOTS.items()},
           'ext_slots':{str(o):sorted(v) for o,v in EXT_SLOT_FIELD.items() if o in EXT_SLOTS},
           'arrays':{str(o):sorted(v) for o,v in ARRAYS.items()},
           'dsgbufs':{str(o):v for o,v in DSGBUFS.items()},
           'options':_opts()},open(_claims_json(rel)+f'.{os.getpid()}','w'))
os.replace(_claims_json(rel)+f'.{os.getpid()}',_claims_json(rel))   # écriture atomique (parcours en parallèle)
if '--diag' in sys.argv:
    seen=collections.Counter()
    for off,ts in list(inst.items()):
        for t in ts:
            if t not in L or rejects[t]==0 or seen[t]>=3: continue
            sz,fields=L[t]
            if valid(off,t,fields): continue
            for fo,ft,fn in fields:
                o=off+fo; p=parse(ft)
                if p[0] in('ptr','fn') and not o&3 and w(o)!=0 and o not in PTR: print('   rejet',t,hex(off),fn,ft,'valeur non relogée',hex(w(o)))
                elif p[0]=='sc' and size(ft)==4 and not o&3 and o in PTR: print('   rejet',t,hex(off),fn,ft,'mot relogé dans un champ entier')
            seen[t]+=1
# typage par la cible : pointeurs non atteints dont la cible est le début d'une instance typée
un=[o for o in PTR if o not in claim]
tgt_typed=sum(1 for o in un if PTR[o]==AREA_ID and w(o) in inst)
in_cov=sum(1 for o in un if covered[o])
print(f'  non atteints {len(un)} ; dont cible = début d\'instance typée {tgt_typed} ; dont mot situé dans une instance typée {in_cov}')
