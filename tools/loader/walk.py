"""Typage des pointeurs relogés (.ptr) par parcours du graphe des structures depuis les racines du chargeur,
avec les dispositions 32 bits des en-têtes C (layouts.json, layouts.py).
  walk.py fix                 → fix.lvl
  walk.py intro_15/intro_15   → niveau (pointeurs vers le fixe comptés, non suivis)
Options : --strict (pas d'heuristique de tableaux), --sans-schema (sans schema/*.py), --diag."""
import sys, json, re, struct, os, collections
from difflib import SequenceMatcher
M="/Volumes/r3env/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
HERE=os.path.dirname(os.path.abspath(__file__)); BUILD=os.path.join(HERE,'..','..','build')
L=json.load(open(os.path.join(BUILD,'loader_layouts.json')))  # layouts.py
SC={'char':1,'signed char':1,'unsigned char':1,'_Bool':1,'short':2,'unsigned short':2,'int':4,'unsigned int':4,
    'long':4,'unsigned long':4,'float':4,'double':8,'long long':8,'unsigned long long':8}
STRICT='--strict' in sys.argv
args=[a for a in sys.argv[1:] if not a.startswith('--')]
rel=args[0]
def loadarea(rel):
    lv=open(os.path.join(M,rel+'.lvl'),'rb').read(); pt=open(os.path.join(M,rel+'.ptr'),'rb').read()
    nbext=struct.unpack('>I',lv[:4])[0]; area=lv[4:]
    n=struct.unpack('>I',pt[:4])[0]
    ints={}
    for i in range(n):
        t,o=struct.unpack_from('>II',pt,4+8*i); ints[o]=t
    return area,ints,nbext
area,PTR,nbext=loadarea(rel)
AREA_ID=0 if rel=='fix' else 2 if os.path.basename(rel)=='transit' else 1   # zones MNC : fixe 0, niveau 1, transition 2
def w(o): return struct.unpack_from('>I',area,o)[0]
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
def rd(off,sz):
    if sz==1: return area[off]
    if sz==2: return struct.unpack_from('>H',area,off)[0]
    return w(off)
def field(off,t,ctx,fields=None,base=None):
    p=parse(t)
    if p[0]=='arr':
        es=size(p[1])
        if es==0: return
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
        if off in PTR:
            tgt_area=PTR[off]; v=w(off)
            pointee=p[1] if p[0]=='ptr' else 'fn'
            pp=parse(pointee) if pointee not in('fn','void') else (pointee,)
            kind='void' if pointee in('void','fn') or pp[0] in('void','fn') else 'typé'
            if off not in claim or claim[off][0]!='typé': claim[off]=(kind,ctx,pointee)
            if tgt_area!=AREA_ID: ext_to_fix[kind]+=1; return
            if kind=='typé':
                n=1
                if not STRICT:
                    if pp[0]=='ptr':          # T** : tableau de pointeurs tant que les mots sont relogés ou nuls
                        k=0
                        while v+4*k+4<=len(area) and (v+4*k in PTR):
                            k+=1
                        n=max(1,k)
                        if n>1: nheur['T** suivi']+=1
                    elif fields is not None and ctx.split('.')[-1].startswith(('d_','a_','d')) :
                        cf=countfield(fields,ctx.split('.')[-1])
                        if cf is not None:
                            ft_=[f for f in fields if f[0]==cf[0]][0][1]; c=rd(base+cf[0],size(ft_)); c=c-0x10000 if size(ft_)==2 and c>=0x8000 else c
                            if 1<c<100000: n=c; nheur['compte voisin']+=1
                es=size(pointee) if pp[0]!='rec' or pp[1] in L else 0
                if pp[0]=='rec' and pp[1] not in L: return
                for i in range(n):
                    if es==0 and i>0: break
                    field(v+i*es,pointee,ctx+'*',None,None)
        return
    # scalaire
    n=size(t)
    for o in range(off&~3,off+n,4):
        if o in PTR and o not in claim:
            claim[o]=('inconnu' if UNKNOWN_NAMES.match(ctx.split('.')[-1]) else 'entier',ctx,t)
OVR_ON='--sans-schema' not in sys.argv
GEO_ELT={13:'GEO_tdstElementDeformationSetInfo',1:'GEO_tdstElementIndexedTriangles',2:'GEO_tdstElementFaceMaps',3:'GEO_tdstElementSprites',4:'GEO_tdstElementTMeshes',
         5:'GEO_tdstElementPoints',6:'GEO_tdstElementLines',7:'GEO_tdstElementSpheres',8:'GEO_tdstElementAlignedBoxes',9:'GEO_tdstElementCones'}
def h16(o): return struct.unpack_from('>h',area,o)[0]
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
    def __init__(s,base,rec,fo=None,fname=None): s.base=base; s.rec=rec; s.fo=fo; s.fname=fname   # fo : décalage du champ annoté
    def w(s,o): return w(o)
    def h16(s,o): return struct.unpack_from('>h',area,o)[0]
    def u16(s,o): return struct.unpack_from('>H',area,o)[0]
    def b(s,o): return area[o]
    def field(s,name):
        for fo,ft,fn in L[s.rec][1]:
            if fn==name:
                n=size(ft); o=s.base+fo
                return area[o] if n==1 else struct.unpack_from('>H',area,o)[0] if n==2 else w(o)
        raise KeyError(s.rec+'.'+name)
    def area(s): return area
    def inptr(s,o): return o in PTR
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
        if OVR_ON and key in OVR:
            o=OVR[key]; t2=o(Ctx(off,rec,fo,fn)) if callable(o) else o
            if t2 is None and callable(o): continue
            if isinstance(t2,list):     # tableau de pointeurs hétérogène : un type de pointeur (ou None) par élément
                po=off+fo
                if po in PTR:
                    claim[po]=('typé',key,'void *[] discriminé')
                    if PTR[po]!=AREA_ID: ext_to_fix['typé']+=1; continue
                    v=w(po)
                    for i,et in enumerate(t2):
                        if et and v+4*i+4<=len(area): field(v+4*i,et,key+'[]',None,None)
                continue
            if isinstance(t2,tuple):
                et,n=t2; n=n(Ctx(off,rec)) if callable(n) else n
                po=off+fo
                if po in PTR:
                    claim[po]=('typé',key,et+'[]')
                    if PTR[po]!=AREA_ID: ext_to_fix['typé']+=1; continue
                    es=size(et); v=w(po)
                    for i in range(max(0,min(int(n),1<<20))):
                        if es==0 or v+i*es>=len(area): break
                        field(v+i*es,et,key+'[]',None,None)
                continue
            if t2: ft=t2
        if OVR_ON and key=='GEO_tdstGeometricObject.d_stListOfElements' and (off+fo) in PTR and (off+16) in PTR:
            n=h16(off+38); tl=w(off+16); el=w(off+fo); claim[off+fo]=('typé',key,'void *[] discriminé')
            for i in range(max(0,min(n,4096))):
                if tl+2*i+2>len(area) or el+4*i+4>len(area): break
                et=GEO_ELT.get(h16(tl+2*i))
                if et: field(el+4*i,'struct '+et+' *',key+'[]',None,None)
            continue
        field(off+fo,ft,key,fields,off)
def run(roots):
    for off,t in roots: field(off,t,'racine')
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
            0x680:12,0x690:12,0x6a0:12,0x6d0:8,0x710:84,0x280:12}[off]
def _arr(R,c,et,n):
    """Pointeur lu au curseur vers un tableau de n éléments de type et (comme une annotation (et, n) du schéma) : le
    mot est réclamé tout de suite, les n éléments deviennent des racines (pas d'heuristique T**)."""
    if c not in PTR: return
    claim[c]=('typé','racine',et+'[]')
    if PTR[c]!=AREA_ID: ext_to_fix['typé']+=1; return
    if parse(et)[0]=='sc': return
    v=w(c); es=size(et)
    for i in range(n): R.append((v+i*es,et))
def _anchor(R,c,et):
    """Ancre de liste (PLD_M_vReadStruct, 12 octets) : premier, dernier (et *), nombre."""
    R.append((c,et+' *')); R.append((c+4,et+' *'))
def fix_roots():
    R=[(0x44,'struct MAT_tdstTransformation *')]                    # PLD_tdstFixHeader.ulUnknown44 → PLD_g_ulFixUnknown44,
                                                                      # relogé, non relu : cible = fin du répertoire, une
                                                                      # transformation identité (forme relevée, 84 octets)
    c=0x48
    _named(R,c,'struct FON_tdstGeneral'); c+=bi(0x640)
    nlev=w(c); c+=4; ndemo=w(c); c+=4                                 # ucNbLevelNames, ucNumberOfDemos
    c+=bi(0x378)*(2*ndemo*12+nlev*30+3*30)                            # noms des démos, de leurs niveaux, des niveaux, 3 noms
    c+=4-(c&3)                                                        # toujours avancé (même aligné)
    nlang=w(c); c+=4
    _arr(R,c,'struct GAM_tdstLanguage',nlang); c+=4                  # GAM_g_stEngineStructure.d_stLanguages
    nt=w(c); c+=4
    for i in range(nt): R.append((c,'struct GLI_tdstTexture_ *')); c+=4
    c+=4*nt                                                           # GLI_g_a_ulTextureChannel
    _named(R,c,'struct IPT_tdstInput'); c+=bi(0x358)
    nk=0                                                              # IPT_g_d_stKeyNames : fin uwKey = 0xFFFF
    if c in PTR and PTR[c]==AREA_ID:                                  # (IPT_fn_p_stFindKeyName), comprise
        while struct.unpack_from('>H',area,w(c)+12*nk)[0]!=0xFFFF: nk+=1
    _arr(R,c,'struct IPT_tdstKeyName',nk+1); c+=4
    for i in range(bi(0x350)//4): R.append((c,'struct IPT_tdstEntryElement *')); c+=4   # GAM_g_a_hDebugInputEntries
    nobj=w(c); c+=4                                                   # PLD_g_stLevelObjectList
    for i in range(nobj): R.append((c,'struct tdstEngineObject_ *' if 'struct tdstEngineObject_' in L else 'struct tdstEngineObject *')); c+=4
    _named(R,c,'struct RND_tdstRandomStructure'); c+=bi(0x6b8)
    nsnd=w(c); c+=4
    _arr(R,c,'unsigned int',nsnd); c+=4                               # PLD_g_d_ulFixSoundEventOffsets (non relogés)
    fs=area[c]; nf=area[c+1]; c+=2                                    # TXT_g_ucFontState, polices chargées
    for i in range(nf): R.append((c,'struct TXT_tdstFont')); c+=bi(0x728)
    if c&3: c+=4-(c&3)
    for i in range(fs): R.append((c,'struct GLI_tdstTexture_ *')); c+=4   # TXT_g_a_p_stFontTextures
    _named(R,c,'struct VID_tdstVideoList'); c+=bi(0x730)
    nm=w(c); c+=4                                                     # marqueurs de musique, utilisés en place
    for i in range(nm): R.append((c,'struct AI_tdstMusicMarkerSlot')); c+=40   # (SND_fn_p_stSetMusicMarkerSlots)
    c+=bi(0x788)*131                                                  # M2D_g_a_lTextHandles
    for i in range(4+35): R.append((c,'struct GLI_tdstMaterial_ *')); c+=4   # matériaux du menu, icônes des pages
    ab=c; R.append((c,'struct PLD_tdstAnimSlot *')); c+=4
    return R,c,[(ab,0,1)]
def _has_transition():
    """fn_bLevelHasTransitionMemory : vrai si la zone de transition (transit.lvl) n'est pas vide."""
    f=os.path.join(M,os.path.dirname(rel),'transit.lvl')
    has=os.path.exists(f) and os.path.getsize(f)>4
    if has!=(w(0x44)!=0): print('  ATTENTION : transit.lvl et PLD_tdstLevelHeader.bTransitionMemory en désaccord')
    return has
def level_roots():
    has=_has_transition()
    R=[]; c=0x48+bi(0x378)*1024                                       # en-tête, chemin de la vignette
    c+=4                                                              # GAM_g_bFreezeEngineAtReinit
    n=w(c); c+=4                                                      # PLD_fn_vReadTextures
    for i in range(1024-n): R.append((c,'struct GLI_tdstTexture_ *')); c+=4
    c+=4*(1024-n)
    if not has:
        R.append((c,'struct GLI_tdstTexture_ *')); c+=4              # GLI_g_p_stLightMapTexture
        R.append((c,'struct GLI_tdstTexture_ *')); c+=4              # GLI_BIG_GLOBALS->ulUnknown5a594 : relogé, sa
                                                                      # cible a la forme d'une texture (comme la précédente)
    _named(R,c,'struct PLD_tdstLevelWorlds'); c+=20
    R.append((c,'struct GAM_tdstSubMapPosition *')); c+=4             # GAM_g_p_stFirstSubMapPosition
    _named(R,c,'struct tdstAlways'); c+=bi(0x600)
    _named(R,c,'struct tdstObjectType'); c+=bi(0x618)
    _named(R,c,'struct PLD_tdstLevelCharacters'); c+=16
    if not has: _arr(R,c,'struct tdstViewportManagement',5); c+=4    # d_stViewportManagement (GAM_C_lMaxViewport)
    _named(R,c,'struct tdstNodeCameraList'); c+=bi(0x680)           # ancre sautée : liste des caméras (ses maillons
                                                                      # désignent l'ancre comme père)
    _anchor(R,c,'struct tdstFamilyList'); c+=bi(0x280)
    _anchor(R,c,'struct tdstAlwaysActiveCharacter'); c+=bi(0x690)
    if not has: _anchor(R,c,'struct tdstNodeMainCharacter'); c+=bi(0x6a0)   # a_pvList604 (MC_fn_hGetFirstMainCharNode)
    R.append((c,'struct HIE_tdstSuperObject *')); c+=4               # caméra de mise au point
    _named(R,c,'struct PLD_tdstLevelMisc'); c+=52
    _named(R,c,'struct SAI_tdstInternalStructure'); c+=bi(0x6d0)
    if not has: _named(R,c,'struct PLD_tdstLevelTransitionObjects'); c+=16
    nm=w(c); c+=4
    _arr(R,c,'struct GLI_tdstMaterial_ *',nm); c+=4                   # GLI_g_d_hVisualMaterials
    R.append((c,'struct DEMO_tdstSOList *')); c+=4                    # DEMO_g_p_stSOList
    nfc=w(c); c+=4                                                    # PLD_fn_vReadFixCharacters
    for i in range(nfc):
        R.append((c,'struct HIE_tdstSuperObject *')); c+=4
        R.append((c,'struct MAT_tdstTransformation')); c+=bi(0x710)
        R.append((c,'struct PLD_tdstFixCharacterTail')); c+=8
    ab=c; R.append((c,'struct PLD_tdstAnimSlot *')); c+=4
    return R,c,[(ab,1,4)]                                             # banques 1 à 4
def transit_roots():
    """Zone de transition (PLD_fn_vReadTransitionArea) : lue au curseur depuis son début, sans en-tête."""
    R=[]; c=0
    _arr(R,c,'struct tdstViewportManagement',5); c+=4
    _anchor(R,c,'struct tdstNodeMainCharacter'); c+=bi(0x6a0)
    _named(R,c,'struct PLD_tdstTransitionWorlds'); c+=24
    _named(R,c,'struct PLD_tdstTransitionObjects'); c+=16
    return R,c,[]
roots,dirend,banks=fix_roots() if AREA_ID==0 else transit_roots() if AREA_ID==2 else level_roots()
# banques d'animations (PLD_fn_vReadAnimationsBanks) : 13 emplacements par banque, puis un mot par emplacement
# occupé (ulStackSize non nul), dans l'ordre des emplacements ; l'emplacement s va dans la table 12 - s
# (fn_vChangeStorageBank). Longueur : PLD_tdstAnimSlot.ulNbElements (écarts entre les tables du fixe).
A3D_SLOT_TYPES=['struct tdstA3dGeneral','struct MTH3D_tdstVector','struct tdstA3dQuaternion','struct tdstA3dHierarchy',
                'struct tdstA3dNTTO','struct tdstA3dFrame','struct tdstA3dChannel','unsigned short','unsigned int',
                'struct tdstA3dKeyFrame','void','struct PLA_tdstMorphTask','struct tdstPLA_DeformationElement']
# 'void' : A3D_g_p_vTable388 (événements ? la forme tdstEvent × ulNbElements échoue dès la 2e à 6e entrée dans le
# fixe, intro_15 et wood_11 : laissé non typé) ; PLA_tdstMorphTask : A3D_g_p_vTable384, PLA_C_ulMorphDataSize = 38
# (pla_doanim_v11.c) ; tdstPLA_DeformationElement : A3D_g_p_stDeformations (8 octets, champs nommés côté PLA)
for ab,first,cnt in banks:
    if ab in PTR:
        v=w(ab); o=v+bi(0x5c8)*13*cnt
        for i in range(13*cnt):
            roots.append((v+20*i,'struct PLD_tdstAnimSlot'))
            if w(v+20*i+8)!=0:
                et=A3D_SLOT_TYPES[i%13]; n=w(v+20*i+4)
                if et=='void': roots.append((o,'void *'))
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
print(f'{rel}: taille {len(area)}, pointeurs internes {tot}, fin du répertoire {dirend:#x}')
print('  atteints', sum(kinds.values()), f'({100*sum(kinds.values())/tot:.1f} %)', dict(kinds))
print('  dont vers une autre zone (fixe)', dict(ext_to_fix))
print('  octets couverts par des instances typées', sum(covered), f'({100*sum(covered)/len(area):.1f} %)')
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
json.dump({'claim':{str(k):v for k,v in claim.items()}},open(os.path.join(BUILD,f'loader_claims_{rel.replace("/","_")}.json'),'w'))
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
