"""Charge une zone .lvl/.ptr et la reloge comme MNC aux adresses d'un instantané ; compare à la mémoire.
EN: Loads a .lvl/.ptr area and relocates it like MNC at the addresses of a snapshot; compares with memory."""
import sys, struct, os
sys.path.insert(0,'.')
from snapmem import Mem
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
M=R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
def load(rel):
    lv=open(os.path.join(M,rel+'.lvl'),'rb').read(); pt=open(os.path.join(M,rel+'.ptr'),'rb').read()
    nbext=struct.unpack('>I',lv[:4])[0]; area=bytearray(lv[4:])
    n=struct.unpack('>I',pt[:4])[0]
    ints=[struct.unpack('>II',pt[4+8*i:12+8*i]) for i in range(n)]
    o=4+8*n
    exts=[struct.unpack('>IIII',pt[o+16*i:o+16*i+16]) for i in range(nbext)]
    return area,ints,exts
def zones(m):
    d=m.data
    return [m.u32(d+0x1f0550+4*z) for z in range(6)],[m.u32(d+0x1ef998+4*z) for z in range(6)]
def resolve(a,bloc):
    if a in (2,3): return a+2-bloc
    return a
def relocate(area,ints,begins,bloc=1):
    for t,off in ints:
        v=struct.unpack_from('>I',area,off)[0]
        struct.pack_into('>I',area,off,(v+begins[resolve(t,bloc)])&0xffffffff)
    return area
if __name__=='__main__':
    m=Mem(sys.argv[1]); rel=sys.argv[2]; z=int(sys.argv[3])
    B,E=zones(m)
    area,ints,exts=load(rel)
    # bloc de transition : déduit (zone 2 ou 3 non nulle)
    # EN: transition block: deduced (area 2 or 3 non-null)
    bloc=int(sys.argv[4]) if len(sys.argv)>4 else 1
    relocate(area,ints,B,bloc)
    mem=m.read(B[z],len(area))
    ptrset=set(o for _,o in ints)
    nd=0; ndp=0; runs=[]
    for off in range(0,len(area)-3,4):
        if area[off:off+4]!=mem[off:off+4]:
            nd+=1
            if off in ptrset: ndp+=1
            if runs and runs[-1][1]==off: runs[-1][1]=off+4
            else: runs.append([off,off+4])
    print(rel,'taille',len(area),'ptr internes',len(ints),'externes',len(exts))
    print('mots différents',nd,'dont pointeurs relogés',ndp,'plages',len(runs))
    for r in runs[:40]: print(' ',hex(r[0]),hex(r[1]),r[1]-r[0])
