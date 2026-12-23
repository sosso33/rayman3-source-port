import sys,json,pickle,glob,os,re,struct
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
sys.path.insert(0,os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tools')))
import difftest as dt
from pefreloc import Pef
p=Pef(os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../mac/fragments/00_Rayman_3.pef')))
G=pickle.load(open('graph.pkl','rb'))
BASE=0x0100e4c0
cap=set()
for d in glob.glob(R3ENV + '/snap*'):
    for x in os.listdir(d):
        m=re.match(r'([0-9a-f]{8})_\d+$',x)
        if m: cap.add(int(m.group(1),16)-BASE)
def norm(o):
    n=G['size'][o]; b=p.code[o:o+n]; out=[]
    for i in range(0,n,4):
        w=struct.unpack('>I',b[i:i+4])[0]
        if w>>26==18: w&=0xFC000003
        out.append(w)
    return tuple(out)
tw={}
for f,c,offs in dt.discover():
    if len(offs)<2: continue
    for o in offs:
        if o in cap: continue
        others=[x for x in offs if x in cap]
        if others:
            same=[x for x in others if x in G['size'] and o in G['size'] and norm(x)==norm(o)]
            tw[hex(o)]=dict(name=c,captured=[hex(x) for x in others],identical=[hex(x) for x in same])
json.dump(tw,open('twins.json','w'),indent=1)
T=[l.split('\t')[0] for l in open('../v9_reste.txt') if l.strip()]
t=[k for k in T if hex(int(k,16)) in tw]
print(len(t),'cibles ont une copie capturée ;', sum(1 for k in t if tw[hex(int(k,16))]['identical']),'identiques')
