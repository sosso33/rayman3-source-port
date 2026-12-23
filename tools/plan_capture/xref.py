import os,sys,re,pickle,bisect
sys.path.insert(0,os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tools')))
import ppcdis
from pefreloc import Pef
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../..'))
p=Pef(ROOT+'/../mac/fragments/00_Rayman_3.pef'); lst=ppcdis.code_listing(p,ROOT+'/build/code.dis.pkl')
G=pickle.load(open('graph.pkl','rb'))
lo,hi=int(sys.argv[1],16),int(sys.argv[2],16) if len(sys.argv)>2 else int(sys.argv[1],16)+1
for f in G['starts']:
    for ins in ppcdis.insns(p,lst,f,G['size'][f]):
        m=re.search(r'(-?0x[0-9a-f]+|-?\d+)\(r2\)',ins.op_str)
        if m:
            r=p.relocs.get(0x8000+int(m.group(1),0))
            if r and r[0]=='data' and lo<=r[1]<hi:
                print(hex(f),G['full'][f][:60],hex(r[1])); break
